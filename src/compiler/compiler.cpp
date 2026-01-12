#include "compiler/compiler.hpp"
#include "compiler/control_flow.hpp"
#include "compiler/stack_lowering.hpp"
#include "codegen/arm64/encoder.hpp"
#include "codegen/arm64/relocations.hpp"
#include "runtime/jit_memory.hpp"
#include <cstring>

namespace asmwasm::compiler {

using namespace arm64;

Compiler::Compiler(JITMemoryRegion& jit_memory)
    : jit_memory_(jit_memory) {}

Result<CompiledModule> Compiler::compile(const Module& module) {
    CompiledModule compiled;

    // Count imported functions
    uint32_t import_funcs = 0;
    for (const auto& imp : module.imports) {
        if (imp.kind == ExternalKind::Function) import_funcs++;
    }

    // Compile each function
    for (size_t i = 0; i < module.codes.size(); ++i) {
        uint32_t func_idx = import_funcs + static_cast<uint32_t>(i);
        auto result = compileFunction(module, func_idx);
        if (!result.ok()) return result.error();
        compiled.functions.push_back(std::move(*result));
    }

    return compiled;
}

Result<CompiledFunction> Compiler::compileFunction(const Module& module, uint32_t func_idx) {
    const FuncType* func_type = module.getFuncType(func_idx);
    if (!func_type) {
        return Error(ErrorCode::UndefinedFunction, "undefined function type");
    }

    // Count imported functions
    uint32_t import_funcs = 0;
    for (const auto& imp : module.imports) {
        if (imp.kind == ExternalKind::Function) import_funcs++;
    }

    uint32_t code_idx = func_idx - import_funcs;
    if (code_idx >= module.codes.size()) {
        return Error(ErrorCode::UndefinedFunction, "no code for function");
    }

    const FuncCode& code = module.codes[code_idx];

    // Setup emitter and managers
    Emitter emitter;
    RelocationManager relocs;
    StackManager stack(emitter);
    ControlFlowManager control(emitter, relocs);

    // Build locals list
    std::vector<ValType> locals = func_type->params;
    for (ValType t : code.expandedLocals()) {
        locals.push_back(t);
    }

    // Calculate frame size
    size_t frame_size = (locals.size() + 32) * 8;
    frame_size = (frame_size + 15) & ~15;

    // Prologue
    // STP x29, x30, [sp, #-frame_size]!
    emitter.emit(Encoder::stpPre(GPR::X29, GPR::X30, GPR::XZR,
                                 -static_cast<int32_t>(frame_size)));
    // MOV x29, sp (ADD X29, SP, #0 - register 31 as Rn is SP in ADD imm)
    emitter.emit(Encoder::addImm(GPR::X29, GPR::XZR, 0, true));

    // Save callee-saved registers (X19=globals, X20=instance, X21=functions)
    emitter.emit(Encoder::strOffset(RegisterConvention::kGlobalsBase, GPR::X29, 16, true));
    emitter.emit(Encoder::strOffset(RegisterConvention::kInstancePtr, GPR::X29, 24, true));
    emitter.emit(Encoder::strOffset(RegisterConvention::kFunctionsBase, GPR::X29, 32, true));

    // Preserve instance pointer in X20
    emitter.emit(Encoder::movReg(RegisterConvention::kInstancePtr, GPR::X0, true));

    // Load memory base into X16 (from instance at X0 offset 0)
    emitter.emit(Encoder::ldrOffset(RegisterConvention::kMemoryBase, GPR::X0, 0, true));

    // Load memory size into X17 (from instance at X0 offset 8)
    emitter.emit(Encoder::ldrOffset(RegisterConvention::kMemoryBound, GPR::X0, 8, true));

    // Load globals base into X19 (from instance at X0 offset 32)
    emitter.emit(Encoder::ldrOffset(RegisterConvention::kGlobalsBase, GPR::X0, 32, true));

    // Load functions table into X21 (from instance at X0 offset 40)
    emitter.emit(Encoder::ldrOffset(RegisterConvention::kFunctionsBase, GPR::X0, 40, true));

    // Initialize locals from parameters
    // Parameters come in X1-X7 (integers) and V0-V7 (floats)
    size_t gpr_arg = 1;  // X0 is instance
    size_t fpr_arg = 0;

    for (size_t i = 0; i < func_type->params.size() && i < locals.size(); ++i) {
        ValType type = func_type->params[i];
        int32_t slot_offset = static_cast<int32_t>(i) * 8 + 40;

        if (isIntegerType(type)) {
            if (gpr_arg < 8) {
                GPR src = static_cast<GPR>(gpr_arg++);
                emitter.emit(Encoder::strOffset(src, GPR::X29, slot_offset, true));
            }
        } else {
            if (fpr_arg < 8) {
                FPR src = static_cast<FPR>(fpr_arg++);
                emitter.emit(Encoder::fstrOffset(src, GPR::X29, slot_offset,
                                                 type == ValType::F64));
            }
        }
    }

    // Enter function as outer block
    FuncType func_block_type;
    func_block_type.results = func_type->results;
    control.enterBlock(func_block_type, 0);

    // Compile instructions
    for (const auto& instr : code.body) {
        Opcode op = instr.opcode;

        switch (op) {
            case Opcode::Nop:
                break;

            case Opcode::Unreachable:
                emitter.emit(Encoder::brk(1));
                break;

            case Opcode::Block: {
                FuncType bt;
                int32_t block_type = std::get<int32_t>(instr.immediate);
                if (block_type != BLOCK_TYPE_VOID) {
                    if (block_type < 0) {
                        ValType vt = static_cast<ValType>(block_type & 0x7F);
                        bt.results.push_back(vt);
                    }
                }
                control.enterBlock(bt, stack.height());
                break;
            }

            case Opcode::Loop: {
                FuncType bt;
                int32_t block_type = std::get<int32_t>(instr.immediate);
                if (block_type != BLOCK_TYPE_VOID) {
                    if (block_type < 0) {
                        ValType vt = static_cast<ValType>(block_type & 0x7F);
                        bt.results.push_back(vt);
                    }
                }
                control.enterLoop(bt, stack.height());
                break;
            }

            case Opcode::If: {
                GPR cond = stack.popToGPR();
                FuncType bt;
                int32_t block_type = std::get<int32_t>(instr.immediate);
                if (block_type != BLOCK_TYPE_VOID) {
                    if (block_type < 0) {
                        ValType vt = static_cast<ValType>(block_type & 0x7F);
                        bt.results.push_back(vt);
                    }
                }
                control.enterIf(bt, stack.height(), cond);
                stack.releaseScratch(cond);
                break;
            }

            case Opcode::Else: {
                // For if blocks with results, we need to:
                // 1. Pop the "then" result to a canonical register (X9)
                // 2. Emit branch over else to end
                // 3. Reset stack to entry height for "else" branch
                if (control.currentIsIfWithResult()) {
                    const auto& result_types = control.currentResultTypes();
                    if (!result_types.empty() && isIntegerType(result_types[0])) {
                        GPR res = stack.popToGPR();
                        if (res != GPR::X9) {
                            emitter.emit(Encoder::movReg(GPR::X9, res, true));
                        }
                        stack.releaseScratch(res);
                    }
                }
                control.enterElse();
                // Reset stack to entry height for else branch
                stack.truncate(control.currentStackHeight());
                break;
            }

            case Opcode::End: {
                // For if blocks with results, pop else result to canonical register
                bool was_if_with_result = control.currentIsIfWithResult();
                // Copy result types before exitBlock() invalidates the reference
                std::vector<ValType> result_types = control.currentResultTypes();

                if (was_if_with_result && !result_types.empty()) {
                    if (isIntegerType(result_types[0])) {
                        GPR res = stack.popToGPR();
                        if (res != GPR::X9) {
                            emitter.emit(Encoder::movReg(GPR::X9, res, true));
                        }
                        stack.releaseScratch(res);
                    }
                }

                control.exitBlock();

                // Push result back onto stack (both branches left result in X9)
                if (was_if_with_result && !result_types.empty()) {
                    if (isIntegerType(result_types[0])) {
                        stack.pushGPR(GPR::X9, result_types[0]);
                    }
                }
                break;
            }

            case Opcode::Br: {
                uint32_t depth = std::get<uint32_t>(instr.immediate);
                control.emitBr(depth);
                break;
            }

            case Opcode::BrIf: {
                uint32_t depth = std::get<uint32_t>(instr.immediate);
                GPR cond = stack.popToGPR();
                control.emitBrIf(depth, cond);
                stack.releaseScratch(cond);
                break;
            }

            case Opcode::Call: {
                uint32_t target_idx = std::get<uint32_t>(instr.immediate);

                // Get target function type
                const FuncType* target_type = module.getFuncType(target_idx);
                if (!target_type) break;

                // Spill all scratch registers to ensure they survive the call
                stack.spillAll();

                // Pop arguments from stack into argument registers
                // Arguments go in X1-X7 (X0 is reserved for instance pointer)
                std::vector<GPR> arg_regs;
                for (size_t i = 0; i < target_type->params.size(); ++i) {
                    if (isIntegerType(target_type->params[target_type->params.size() - 1 - i])) {
                        GPR r = stack.popToGPR();
                        arg_regs.push_back(r);
                    }
                    // TODO: handle float arguments
                }

                // Move arguments to X1-X7 (in reverse order since we popped in reverse)
                for (size_t i = 0; i < arg_regs.size() && i < 7; ++i) {
                    GPR target = static_cast<GPR>(static_cast<int>(GPR::X1) + i);
                    GPR src = arg_regs[arg_regs.size() - 1 - i];
                    if (src != target) {
                        emitter.emit(Encoder::movReg(target, src, true));
                    }
                    stack.releaseScratch(src);
                }

                // Load function pointer from functions table [X21, target_idx * 8]
                int32_t func_offset = static_cast<int32_t>(target_idx) * 8;
                emitter.emit(Encoder::ldrOffset(GPR::X8, RegisterConvention::kFunctionsBase, func_offset, true));

                // X0 = instance pointer (from X20)
                emitter.emit(Encoder::movReg(GPR::X0, RegisterConvention::kInstancePtr, true));

                // Call the function
                emitter.emit(Encoder::blr(GPR::X8));

                // Handle return value
                if (!target_type->results.empty()) {
                    ValType rt = target_type->results[0];
                    if (isIntegerType(rt)) {
                        // Result is in X0, move to a scratch register and push
                        GPR result = stack.getScratchGPR();
                        if (result != GPR::X0) {
                            emitter.emit(Encoder::movReg(result, GPR::X0, true));
                        }
                        stack.pushGPR(result, rt);
                    }
                    // TODO: handle float returns
                }
                break;
            }

            case Opcode::Return: {
                // Load return value into X0 or V0
                if (!func_type->results.empty()) {
                    ValType rt = func_type->results[0];
                    if (isIntegerType(rt)) {
                        GPR val = stack.popToGPR();
                        if (val != GPR::X0) {
                            emitter.emit(Encoder::movReg(GPR::X0, val, true));
                        }
                    } else {
                        FPR val = stack.popToFPR();
                        if (val != FPR::V0) {
                            emitter.emit(Encoder::fmovReg(FPR::V0, val, rt == ValType::F64));
                        }
                    }
                }

                // Epilogue - restore callee-saved registers
                emitter.emit(Encoder::ldrOffset(RegisterConvention::kGlobalsBase, GPR::X29, 16, true));
                emitter.emit(Encoder::ldrOffset(RegisterConvention::kInstancePtr, GPR::X29, 24, true));
                emitter.emit(Encoder::ldrOffset(RegisterConvention::kFunctionsBase, GPR::X29, 32, true));
                emitter.emit(Encoder::ldpPost(GPR::X29, GPR::X30, GPR::XZR,
                                              static_cast<int32_t>(frame_size)));
                emitter.emit(Encoder::ret());
                break;
            }

            case Opcode::Drop:
                stack.drop();
                break;

            case Opcode::I32Const:
                stack.pushConstI32(std::get<int32_t>(instr.immediate));
                break;

            case Opcode::I64Const:
                stack.pushConstI64(std::get<int64_t>(instr.immediate));
                break;

            case Opcode::F32Const:
                stack.pushConstF32(std::get<float>(instr.immediate));
                break;

            case Opcode::F64Const:
                stack.pushConstF64(std::get<double>(instr.immediate));
                break;

            case Opcode::LocalGet: {
                uint32_t idx = std::get<uint32_t>(instr.immediate);
                int32_t offset = static_cast<int32_t>(idx) * 8 + 40;
                ValType type = locals[idx];

                if (isIntegerType(type)) {
                    GPR r = stack.getScratchGPR();
                    emitter.emit(Encoder::ldrOffset(r, GPR::X29, offset, type == ValType::I64));
                    stack.pushGPR(r, type);
                } else {
                    FPR r = stack.getScratchFPR();
                    emitter.emit(Encoder::fldrOffset(r, GPR::X29, offset, type == ValType::F64));
                    stack.pushFPR(r, type);
                }
                break;
            }

            case Opcode::LocalSet: {
                uint32_t idx = std::get<uint32_t>(instr.immediate);
                int32_t offset = static_cast<int32_t>(idx) * 8 + 40;
                ValType type = locals[idx];

                if (isIntegerType(type)) {
                    GPR r = stack.popToGPR();
                    emitter.emit(Encoder::strOffset(r, GPR::X29, offset, type == ValType::I64));
                    stack.releaseScratch(r);
                } else {
                    FPR r = stack.popToFPR();
                    emitter.emit(Encoder::fstrOffset(r, GPR::X29, offset, type == ValType::F64));
                    stack.releaseScratch(r);
                }
                break;
            }

            case Opcode::LocalTee: {
                uint32_t idx = std::get<uint32_t>(instr.immediate);
                int32_t offset = static_cast<int32_t>(idx) * 8 + 40;
                ValType type = locals[idx];

                if (isIntegerType(type)) {
                    GPR r = stack.popToGPR();
                    emitter.emit(Encoder::strOffset(r, GPR::X29, offset, type == ValType::I64));
                    stack.pushGPR(r, type);
                } else {
                    FPR r = stack.popToFPR();
                    emitter.emit(Encoder::fstrOffset(r, GPR::X29, offset, type == ValType::F64));
                    stack.pushFPR(r, type);
                }
                break;
            }

            // Global variable access
            case Opcode::GlobalGet: {
                uint32_t idx = std::get<uint32_t>(instr.immediate);
                int32_t offset = static_cast<int32_t>(idx) * 8;
                ValType type = module.globals[idx].type.type;

                if (isIntegerType(type)) {
                    GPR r = stack.getScratchGPR();
                    emitter.emit(Encoder::ldrOffset(r, RegisterConvention::kGlobalsBase, offset, type == ValType::I64));
                    stack.pushGPR(r, type);
                } else {
                    FPR r = stack.getScratchFPR();
                    emitter.emit(Encoder::fldrOffset(r, RegisterConvention::kGlobalsBase, offset, type == ValType::F64));
                    stack.pushFPR(r, type);
                }
                break;
            }

            case Opcode::GlobalSet: {
                uint32_t idx = std::get<uint32_t>(instr.immediate);
                int32_t offset = static_cast<int32_t>(idx) * 8;
                ValType type = module.globals[idx].type.type;

                if (isIntegerType(type)) {
                    GPR r = stack.popToGPR();
                    emitter.emit(Encoder::strOffset(r, RegisterConvention::kGlobalsBase, offset, type == ValType::I64));
                    stack.releaseScratch(r);
                } else {
                    FPR r = stack.popToFPR();
                    emitter.emit(Encoder::fstrOffset(r, RegisterConvention::kGlobalsBase, offset, type == ValType::F64));
                    stack.releaseScratch(r);
                }
                break;
            }

            // Integer arithmetic
            case Opcode::I32Add:
            case Opcode::I64Add: {
                bool is64 = op == Opcode::I64Add;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::addReg(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32Sub:
            case Opcode::I64Sub: {
                bool is64 = op == Opcode::I64Sub;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::subReg(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32Mul:
            case Opcode::I64Mul: {
                bool is64 = op == Opcode::I64Mul;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::mul(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32DivS:
            case Opcode::I64DivS: {
                bool is64 = op == Opcode::I64DivS;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::sdiv(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32DivU:
            case Opcode::I64DivU: {
                bool is64 = op == Opcode::I64DivU;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::udiv(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32And:
            case Opcode::I64And: {
                bool is64 = op == Opcode::I64And;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::andReg(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32Or:
            case Opcode::I64Or: {
                bool is64 = op == Opcode::I64Or;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::orrReg(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32Xor:
            case Opcode::I64Xor: {
                bool is64 = op == Opcode::I64Xor;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::eorReg(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32Shl:
            case Opcode::I64Shl: {
                bool is64 = op == Opcode::I64Shl;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::lslReg(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32ShrS:
            case Opcode::I64ShrS: {
                bool is64 = op == Opcode::I64ShrS;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::asrReg(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32ShrU:
            case Opcode::I64ShrU: {
                bool is64 = op == Opcode::I64ShrU;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::lsrReg(a, a, b, is64));
                stack.pushGPR(a, is64 ? ValType::I64 : ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            // Comparisons
            case Opcode::I32Eqz:
            case Opcode::I64Eqz: {
                bool is64 = op == Opcode::I64Eqz;
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpImm(a, 0, is64));
                emitter.emit(Encoder::cset(a, Cond::EQ, false));
                stack.pushGPR(a, ValType::I32);
                break;
            }

            case Opcode::I32Eq:
            case Opcode::I64Eq: {
                bool is64 = op == Opcode::I64Eq;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpReg(a, b, is64));
                emitter.emit(Encoder::cset(a, Cond::EQ, false));
                stack.pushGPR(a, ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32Ne:
            case Opcode::I64Ne: {
                bool is64 = op == Opcode::I64Ne;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpReg(a, b, is64));
                emitter.emit(Encoder::cset(a, Cond::NE, false));
                stack.pushGPR(a, ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32LtS:
            case Opcode::I64LtS: {
                bool is64 = op == Opcode::I64LtS;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpReg(a, b, is64));
                emitter.emit(Encoder::cset(a, Cond::LT, false));
                stack.pushGPR(a, ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32LtU:
            case Opcode::I64LtU: {
                bool is64 = op == Opcode::I64LtU;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpReg(a, b, is64));
                emitter.emit(Encoder::cset(a, Cond::LO, false));
                stack.pushGPR(a, ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32GtS:
            case Opcode::I64GtS: {
                bool is64 = op == Opcode::I64GtS;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpReg(a, b, is64));
                emitter.emit(Encoder::cset(a, Cond::GT, false));
                stack.pushGPR(a, ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32GtU:
            case Opcode::I64GtU: {
                bool is64 = op == Opcode::I64GtU;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpReg(a, b, is64));
                emitter.emit(Encoder::cset(a, Cond::HI, false));
                stack.pushGPR(a, ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32LeS:
            case Opcode::I64LeS: {
                bool is64 = op == Opcode::I64LeS;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpReg(a, b, is64));
                emitter.emit(Encoder::cset(a, Cond::LE, false));
                stack.pushGPR(a, ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32LeU:
            case Opcode::I64LeU: {
                bool is64 = op == Opcode::I64LeU;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpReg(a, b, is64));
                emitter.emit(Encoder::cset(a, Cond::LS, false));
                stack.pushGPR(a, ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32GeS:
            case Opcode::I64GeS: {
                bool is64 = op == Opcode::I64GeS;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpReg(a, b, is64));
                emitter.emit(Encoder::cset(a, Cond::GE, false));
                stack.pushGPR(a, ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::I32GeU:
            case Opcode::I64GeU: {
                bool is64 = op == Opcode::I64GeU;
                GPR b = stack.popToGPR();
                GPR a = stack.popToGPR();
                emitter.emit(Encoder::cmpReg(a, b, is64));
                emitter.emit(Encoder::cset(a, Cond::HS, false));
                stack.pushGPR(a, ValType::I32);
                stack.releaseScratch(b);
                break;
            }

            // Floating-point arithmetic
            case Opcode::F32Add:
            case Opcode::F64Add: {
                bool is64 = op == Opcode::F64Add;
                FPR b = stack.popToFPR();
                FPR a = stack.popToFPR();
                emitter.emit(Encoder::fadd(a, a, b, is64));
                stack.pushFPR(a, is64 ? ValType::F64 : ValType::F32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::F32Sub:
            case Opcode::F64Sub: {
                bool is64 = op == Opcode::F64Sub;
                FPR b = stack.popToFPR();
                FPR a = stack.popToFPR();
                emitter.emit(Encoder::fsub(a, a, b, is64));
                stack.pushFPR(a, is64 ? ValType::F64 : ValType::F32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::F32Mul:
            case Opcode::F64Mul: {
                bool is64 = op == Opcode::F64Mul;
                FPR b = stack.popToFPR();
                FPR a = stack.popToFPR();
                emitter.emit(Encoder::fmul(a, a, b, is64));
                stack.pushFPR(a, is64 ? ValType::F64 : ValType::F32);
                stack.releaseScratch(b);
                break;
            }

            case Opcode::F32Div:
            case Opcode::F64Div: {
                bool is64 = op == Opcode::F64Div;
                FPR b = stack.popToFPR();
                FPR a = stack.popToFPR();
                emitter.emit(Encoder::fdiv(a, a, b, is64));
                stack.pushFPR(a, is64 ? ValType::F64 : ValType::F32);
                stack.releaseScratch(b);
                break;
            }

            // Memory loads
            case Opcode::I32Load: {
                const auto& memarg = std::get<MemArg>(instr.immediate);
                GPR addr = stack.popToGPR();
                // Add offset to address
                if (memarg.offset > 0) {
                    emitter.loadImm32(GPR::X8, memarg.offset);
                    emitter.emit(Encoder::addReg(addr, addr, GPR::X8, true));
                }
                // Load: LDR Waddr, [X16, Xaddr]
                emitter.emit(Encoder::ldrReg(addr, RegisterConvention::kMemoryBase, addr, false));
                stack.pushGPR(addr, ValType::I32);
                break;
            }

            case Opcode::I64Load: {
                const auto& memarg = std::get<MemArg>(instr.immediate);
                GPR addr = stack.popToGPR();
                if (memarg.offset > 0) {
                    emitter.loadImm32(GPR::X8, memarg.offset);
                    emitter.emit(Encoder::addReg(addr, addr, GPR::X8, true));
                }
                emitter.emit(Encoder::ldrReg(addr, RegisterConvention::kMemoryBase, addr, true));
                stack.pushGPR(addr, ValType::I64);
                break;
            }

            // Memory stores
            case Opcode::I32Store: {
                const auto& memarg = std::get<MemArg>(instr.immediate);
                GPR val = stack.popToGPR();
                GPR addr = stack.popToGPR();
                if (memarg.offset > 0) {
                    emitter.loadImm32(GPR::X8, memarg.offset);
                    emitter.emit(Encoder::addReg(addr, addr, GPR::X8, true));
                }
                emitter.emit(Encoder::strReg(val, RegisterConvention::kMemoryBase, addr, false));
                stack.releaseScratch(val);
                stack.releaseScratch(addr);
                break;
            }

            case Opcode::I64Store: {
                const auto& memarg = std::get<MemArg>(instr.immediate);
                GPR val = stack.popToGPR();
                GPR addr = stack.popToGPR();
                if (memarg.offset > 0) {
                    emitter.loadImm32(GPR::X8, memarg.offset);
                    emitter.emit(Encoder::addReg(addr, addr, GPR::X8, true));
                }
                emitter.emit(Encoder::strReg(val, RegisterConvention::kMemoryBase, addr, true));
                stack.releaseScratch(val);
                stack.releaseScratch(addr);
                break;
            }

            default:
                // Unsupported opcode - emit nop
                emitter.emit(Encoder::nop());
                break;
        }
    }

    // Resolve relocations
    relocs.resolve(emitter.code());

    // Emit epilogue and return (for implicit return at end of function)
    // If the function has results, pop them to return registers
    if (!func_type->results.empty() && stack.height() > 0) {
        ValType rt = func_type->results[0];
        if (isIntegerType(rt)) {
            GPR val = stack.popToGPR();
            if (val != GPR::X0) {
                emitter.emit(Encoder::movReg(GPR::X0, val, true));
            }
        } else {
            FPR val = stack.popToFPR();
            if (val != FPR::V0) {
                emitter.emit(Encoder::fmovReg(FPR::V0, val, rt == ValType::F64));
            }
        }
    }

    // Epilogue: restore callee-saved registers and frame, then return
    emitter.emit(Encoder::ldrOffset(RegisterConvention::kGlobalsBase, GPR::X29, 16, true));
    emitter.emit(Encoder::ldrOffset(RegisterConvention::kInstancePtr, GPR::X29, 24, true));
    emitter.emit(Encoder::ldrOffset(RegisterConvention::kFunctionsBase, GPR::X29, 32, true));
    emitter.emit(Encoder::ldpPost(GPR::X29, GPR::X30, GPR::XZR,
                                  static_cast<int32_t>(frame_size)));
    emitter.emit(Encoder::ret());

    // Allocate JIT memory and copy code
    size_t code_size = emitter.size();
    void* code_ptr = nullptr;

    {
        JITWriteGuard guard;
        code_ptr = jit_memory_.allocate(code_size, 16);
        if (!code_ptr) {
            return Error(ErrorCode::JITAllocationFailed, "failed to allocate JIT memory");
        }
        emitter.copyTo(code_ptr);
        invalidateICache(code_ptr, code_size);
    }

    CompiledFunction func;
    func.code = code_ptr;
    func.code_size = code_size;
    func.func_idx = func_idx;

    return func;
}

}  // namespace asmwasm::compiler
