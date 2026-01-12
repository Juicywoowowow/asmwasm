#include "validation/type_checker.hpp"
#include "binary/opcodes.hpp"

namespace asmwasm {

TypeChecker::TypeChecker(const Module& module, uint32_t func_idx)
    : module_(module), func_idx_(func_idx) {

    func_type_ = module_.getFuncType(func_idx);

    // Build locals list: params + locals
    if (func_type_) {
        for (ValType t : func_type_->params) {
            locals_.push_back(t);
        }
    }

    // Count imported functions
    uint32_t import_funcs = 0;
    for (const auto& imp : module_.imports) {
        if (imp.kind == ExternalKind::Function) import_funcs++;
    }

    uint32_t local_idx = func_idx - import_funcs;
    if (local_idx < module_.codes.size()) {
        for (ValType t : module_.codes[local_idx].expandedLocals()) {
            locals_.push_back(t);
        }
    }
}

Result<void> TypeChecker::push(ValType type) {
    stack_.push_back(type);
    return Result<void>();
}

Result<ValType> TypeChecker::pop() {
    if (!control_.empty() && control_.back().unreachable &&
        stack_.size() == control_.back().height) {
        // Polymorphic stack in unreachable code
        return ValType::I32;  // Return arbitrary type
    }

    if (stack_.empty() || (!control_.empty() && stack_.size() <= control_.back().height)) {
        return Error(ErrorCode::StackUnderflow, "operand stack underflow");
    }

    ValType type = stack_.back();
    stack_.pop_back();
    return type;
}

Result<void> TypeChecker::popExpect(ValType expected) {
    auto result = pop();
    if (!result.ok()) return result.error();

    if (!control_.empty() && control_.back().unreachable) {
        return Result<void>();  // Accept any type in unreachable
    }

    if (*result != expected) {
        return Error(ErrorCode::TypeMismatch,
                    std::string("expected ") + valTypeName(expected) +
                    " but got " + valTypeName(*result));
    }
    return Result<void>();
}

Result<void> TypeChecker::popExpectI32() {
    return popExpect(ValType::I32);
}

Result<void> TypeChecker::pushControl(ControlFrame::Kind kind, const FuncType& type) {
    ControlFrame frame;
    frame.kind = kind;
    frame.type = type;
    frame.height = stack_.size();
    frame.unreachable = false;
    frame.has_else = false;

    // Push block parameters onto stack
    for (ValType t : type.params) {
        TRY(popExpect(t));
    }

    control_.push_back(frame);
    return Result<void>();
}

Result<void> TypeChecker::popControl() {
    if (control_.empty()) {
        return Error(ErrorCode::InvalidBranchTarget, "control stack underflow");
    }

    // Copy the frame data before popping (avoid dangling reference)
    FuncType frame_type = control_.back().type;
    size_t frame_height = control_.back().height;

    // Check that stack matches block results
    for (size_t i = 0; i < frame_type.results.size(); ++i) {
        TRY(popExpect(frame_type.results[frame_type.results.size() - 1 - i]));
    }

    if (stack_.size() != frame_height) {
        return Error(ErrorCode::TypeMismatch, "stack height mismatch at block end");
    }

    control_.pop_back();

    // Push results onto stack
    for (ValType t : frame_type.results) {
        TRY(push(t));
    }

    return Result<void>();
}

ControlFrame& TypeChecker::getLabel(uint32_t depth) {
    return control_[control_.size() - 1 - depth];
}

FuncType TypeChecker::blockType(int32_t type) const {
    FuncType ft;
    if (type == BLOCK_TYPE_VOID || type == static_cast<int32_t>(static_cast<int8_t>(0x40))) {
        // No params or results (0x40 as unsigned or sign-extended)
    } else if (type >= 0) {
        // Type index
        if (static_cast<uint32_t>(type) < module_.types.size()) {
            return module_.types[type];
        }
    } else {
        // Value type - negative values are sign-extended from single byte
        // 0x7F (-1) = i32, 0x7E (-2) = i64, 0x7D (-3) = f32, 0x7C (-4) = f64
        switch (type) {
            case -1: ft.results.push_back(ValType::I32); break;  // 0x7F
            case -2: ft.results.push_back(ValType::I64); break;  // 0x7E
            case -3: ft.results.push_back(ValType::F32); break;  // 0x7D
            case -4: ft.results.push_back(ValType::F64); break;  // 0x7C
        }
    }
    return ft;
}

Result<void> TypeChecker::check() {
    if (!func_type_) {
        return Error(ErrorCode::UndefinedFunction, "undefined function type");
    }

    // Initialize with function as outermost block
    FuncType func_block_type;
    func_block_type.results = func_type_->results;
    TRY(pushControl(ControlFrame::Kind::Block, func_block_type));

    // Get function body
    uint32_t import_funcs = 0;
    for (const auto& imp : module_.imports) {
        if (imp.kind == ExternalKind::Function) import_funcs++;
    }

    uint32_t local_idx = func_idx_ - import_funcs;
    if (local_idx >= module_.codes.size()) {
        return Error(ErrorCode::UndefinedFunction, "no code for function");
    }

    const Expression& body = module_.codes[local_idx].body;

    for (const auto& instr : body) {
        TRY(checkInstruction(instr));
    }

    return Result<void>();
}

Result<void> TypeChecker::checkInstruction(const Instruction& instr) {
    Opcode op = instr.opcode;

    switch (op) {
        case Opcode::Unreachable:
            if (!control_.empty()) {
                control_.back().unreachable = true;
            }
            break;

        case Opcode::Nop:
            break;

        case Opcode::Block:
        case Opcode::Loop: {
            int32_t bt = std::get<int32_t>(instr.immediate);
            FuncType type = blockType(bt);
            TRY(pushControl(op == Opcode::Loop ? ControlFrame::Kind::Loop
                                               : ControlFrame::Kind::Block, type));
            break;
        }

        case Opcode::If: {
            TRY(popExpectI32());
            int32_t bt = std::get<int32_t>(instr.immediate);
            FuncType type = blockType(bt);
            TRY(pushControl(ControlFrame::Kind::If, type));
            break;
        }

        case Opcode::Else: {
            if (control_.empty() || control_.back().kind != ControlFrame::Kind::If) {
                return Error(ErrorCode::TypeMismatch, "else without matching if");
            }
            // For Else, we need to:
            // 1. Check that "then" branch left correct results
            // 2. Reset stack to block entry height
            // 3. Start "else" branch (which must also produce same results)
            FuncType if_type = control_.back().type;
            size_t if_height = control_.back().height;

            // Check "then" results
            for (size_t i = 0; i < if_type.results.size(); ++i) {
                TRY(popExpect(if_type.results[if_type.results.size() - 1 - i]));
            }

            if (stack_.size() != if_height) {
                return Error(ErrorCode::TypeMismatch, "stack height mismatch at else");
            }

            // Pop the if frame and push else frame (don't push results back)
            control_.pop_back();

            ControlFrame frame;
            frame.kind = ControlFrame::Kind::Block;
            frame.type = if_type;
            frame.height = stack_.size();
            frame.unreachable = false;
            frame.has_else = true;
            control_.push_back(frame);
            break;
        }

        case Opcode::End:
            TRY(popControl());
            break;

        case Opcode::Br: {
            uint32_t depth = std::get<uint32_t>(instr.immediate);
            TRY(checkBr(depth));
            if (!control_.empty()) {
                control_.back().unreachable = true;
            }
            break;
        }

        case Opcode::BrIf: {
            TRY(popExpectI32());
            uint32_t depth = std::get<uint32_t>(instr.immediate);
            TRY(checkBr(depth));
            break;
        }

        case Opcode::BrTable: {
            TRY(popExpectI32());
            const auto& br_table = std::get<BrTableImm>(instr.immediate);
            TRY(checkBrTable(br_table));
            if (!control_.empty()) {
                control_.back().unreachable = true;
            }
            break;
        }

        case Opcode::Return: {
            if (func_type_) {
                for (size_t i = func_type_->results.size(); i > 0; --i) {
                    TRY(popExpect(func_type_->results[i - 1]));
                }
            }
            if (!control_.empty()) {
                control_.back().unreachable = true;
            }
            break;
        }

        case Opcode::Call: {
            uint32_t idx = std::get<uint32_t>(instr.immediate);
            TRY(checkCall(idx));
            break;
        }

        case Opcode::CallIndirect: {
            TRY(popExpectI32());  // Table index
            uint32_t type_idx = std::get<uint32_t>(instr.immediate);
            TRY(checkCallIndirect(type_idx));
            break;
        }

        case Opcode::Drop:
            TRY(pop());
            break;

        case Opcode::Select: {
            TRY(popExpectI32());
            auto t1 = pop();
            if (!t1.ok()) return t1.error();
            TRY(popExpect(*t1));
            TRY(push(*t1));
            break;
        }

        case Opcode::LocalGet: {
            uint32_t idx = std::get<uint32_t>(instr.immediate);
            if (idx >= locals_.size()) {
                return Error(ErrorCode::UndefinedLocal, "undefined local");
            }
            TRY(push(locals_[idx]));
            break;
        }

        case Opcode::LocalSet: {
            uint32_t idx = std::get<uint32_t>(instr.immediate);
            if (idx >= locals_.size()) {
                return Error(ErrorCode::UndefinedLocal, "undefined local");
            }
            TRY(popExpect(locals_[idx]));
            break;
        }

        case Opcode::LocalTee: {
            uint32_t idx = std::get<uint32_t>(instr.immediate);
            if (idx >= locals_.size()) {
                return Error(ErrorCode::UndefinedLocal, "undefined local");
            }
            TRY(popExpect(locals_[idx]));
            TRY(push(locals_[idx]));
            break;
        }

        case Opcode::GlobalGet: {
            uint32_t idx = std::get<uint32_t>(instr.immediate);
            if (idx >= module_.globals.size()) {
                return Error(ErrorCode::UndefinedGlobal, "undefined global");
            }
            TRY(push(module_.globals[idx].type.type));
            break;
        }

        case Opcode::GlobalSet: {
            uint32_t idx = std::get<uint32_t>(instr.immediate);
            if (idx >= module_.globals.size()) {
                return Error(ErrorCode::UndefinedGlobal, "undefined global");
            }
            if (!module_.globals[idx].type.mutable_) {
                return Error(ErrorCode::ImmutableGlobal, "cannot set immutable global");
            }
            TRY(popExpect(module_.globals[idx].type.type));
            break;
        }

        // Memory loads
        case Opcode::I32Load:
        case Opcode::I32Load8S:
        case Opcode::I32Load8U:
        case Opcode::I32Load16S:
        case Opcode::I32Load16U:
            TRY(popExpectI32());
            TRY(push(ValType::I32));
            break;

        case Opcode::I64Load:
        case Opcode::I64Load8S:
        case Opcode::I64Load8U:
        case Opcode::I64Load16S:
        case Opcode::I64Load16U:
        case Opcode::I64Load32S:
        case Opcode::I64Load32U:
            TRY(popExpectI32());
            TRY(push(ValType::I64));
            break;

        case Opcode::F32Load:
            TRY(popExpectI32());
            TRY(push(ValType::F32));
            break;

        case Opcode::F64Load:
            TRY(popExpectI32());
            TRY(push(ValType::F64));
            break;

        // Memory stores
        case Opcode::I32Store:
        case Opcode::I32Store8:
        case Opcode::I32Store16:
            TRY(popExpect(ValType::I32));
            TRY(popExpectI32());
            break;

        case Opcode::I64Store:
        case Opcode::I64Store8:
        case Opcode::I64Store16:
        case Opcode::I64Store32:
            TRY(popExpect(ValType::I64));
            TRY(popExpectI32());
            break;

        case Opcode::F32Store:
            TRY(popExpect(ValType::F32));
            TRY(popExpectI32());
            break;

        case Opcode::F64Store:
            TRY(popExpect(ValType::F64));
            TRY(popExpectI32());
            break;

        case Opcode::MemorySize:
            TRY(push(ValType::I32));
            break;

        case Opcode::MemoryGrow:
            TRY(popExpectI32());
            TRY(push(ValType::I32));
            break;

        // Constants
        case Opcode::I32Const:
            TRY(push(ValType::I32));
            break;

        case Opcode::I64Const:
            TRY(push(ValType::I64));
            break;

        case Opcode::F32Const:
            TRY(push(ValType::F32));
            break;

        case Opcode::F64Const:
            TRY(push(ValType::F64));
            break;

        // i32 unary
        case Opcode::I32Eqz:
            TRY(popExpect(ValType::I32));
            TRY(push(ValType::I32));
            break;

        // i32 comparison
        case Opcode::I32Eq:
        case Opcode::I32Ne:
        case Opcode::I32LtS:
        case Opcode::I32LtU:
        case Opcode::I32GtS:
        case Opcode::I32GtU:
        case Opcode::I32LeS:
        case Opcode::I32LeU:
        case Opcode::I32GeS:
        case Opcode::I32GeU:
            TRY(popExpect(ValType::I32));
            TRY(popExpect(ValType::I32));
            TRY(push(ValType::I32));
            break;

        // i64 unary
        case Opcode::I64Eqz:
            TRY(popExpect(ValType::I64));
            TRY(push(ValType::I32));
            break;

        // i64 comparison
        case Opcode::I64Eq:
        case Opcode::I64Ne:
        case Opcode::I64LtS:
        case Opcode::I64LtU:
        case Opcode::I64GtS:
        case Opcode::I64GtU:
        case Opcode::I64LeS:
        case Opcode::I64LeU:
        case Opcode::I64GeS:
        case Opcode::I64GeU:
            TRY(popExpect(ValType::I64));
            TRY(popExpect(ValType::I64));
            TRY(push(ValType::I32));
            break;

        // f32 comparison
        case Opcode::F32Eq:
        case Opcode::F32Ne:
        case Opcode::F32Lt:
        case Opcode::F32Gt:
        case Opcode::F32Le:
        case Opcode::F32Ge:
            TRY(popExpect(ValType::F32));
            TRY(popExpect(ValType::F32));
            TRY(push(ValType::I32));
            break;

        // f64 comparison
        case Opcode::F64Eq:
        case Opcode::F64Ne:
        case Opcode::F64Lt:
        case Opcode::F64Gt:
        case Opcode::F64Le:
        case Opcode::F64Ge:
            TRY(popExpect(ValType::F64));
            TRY(popExpect(ValType::F64));
            TRY(push(ValType::I32));
            break;

        // i32 unary arithmetic
        case Opcode::I32Clz:
        case Opcode::I32Ctz:
        case Opcode::I32Popcnt:
            TRY(popExpect(ValType::I32));
            TRY(push(ValType::I32));
            break;

        // i32 binary arithmetic
        case Opcode::I32Add:
        case Opcode::I32Sub:
        case Opcode::I32Mul:
        case Opcode::I32DivS:
        case Opcode::I32DivU:
        case Opcode::I32RemS:
        case Opcode::I32RemU:
        case Opcode::I32And:
        case Opcode::I32Or:
        case Opcode::I32Xor:
        case Opcode::I32Shl:
        case Opcode::I32ShrS:
        case Opcode::I32ShrU:
        case Opcode::I32Rotl:
        case Opcode::I32Rotr:
            TRY(popExpect(ValType::I32));
            TRY(popExpect(ValType::I32));
            TRY(push(ValType::I32));
            break;

        // i64 unary arithmetic
        case Opcode::I64Clz:
        case Opcode::I64Ctz:
        case Opcode::I64Popcnt:
            TRY(popExpect(ValType::I64));
            TRY(push(ValType::I64));
            break;

        // i64 binary arithmetic
        case Opcode::I64Add:
        case Opcode::I64Sub:
        case Opcode::I64Mul:
        case Opcode::I64DivS:
        case Opcode::I64DivU:
        case Opcode::I64RemS:
        case Opcode::I64RemU:
        case Opcode::I64And:
        case Opcode::I64Or:
        case Opcode::I64Xor:
        case Opcode::I64Shl:
        case Opcode::I64ShrS:
        case Opcode::I64ShrU:
        case Opcode::I64Rotl:
        case Opcode::I64Rotr:
            TRY(popExpect(ValType::I64));
            TRY(popExpect(ValType::I64));
            TRY(push(ValType::I64));
            break;

        // f32 unary
        case Opcode::F32Abs:
        case Opcode::F32Neg:
        case Opcode::F32Ceil:
        case Opcode::F32Floor:
        case Opcode::F32Trunc:
        case Opcode::F32Nearest:
        case Opcode::F32Sqrt:
            TRY(popExpect(ValType::F32));
            TRY(push(ValType::F32));
            break;

        // f32 binary
        case Opcode::F32Add:
        case Opcode::F32Sub:
        case Opcode::F32Mul:
        case Opcode::F32Div:
        case Opcode::F32Min:
        case Opcode::F32Max:
        case Opcode::F32Copysign:
            TRY(popExpect(ValType::F32));
            TRY(popExpect(ValType::F32));
            TRY(push(ValType::F32));
            break;

        // f64 unary
        case Opcode::F64Abs:
        case Opcode::F64Neg:
        case Opcode::F64Ceil:
        case Opcode::F64Floor:
        case Opcode::F64Trunc:
        case Opcode::F64Nearest:
        case Opcode::F64Sqrt:
            TRY(popExpect(ValType::F64));
            TRY(push(ValType::F64));
            break;

        // f64 binary
        case Opcode::F64Add:
        case Opcode::F64Sub:
        case Opcode::F64Mul:
        case Opcode::F64Div:
        case Opcode::F64Min:
        case Opcode::F64Max:
        case Opcode::F64Copysign:
            TRY(popExpect(ValType::F64));
            TRY(popExpect(ValType::F64));
            TRY(push(ValType::F64));
            break;

        // Conversions
        case Opcode::I32WrapI64:
            TRY(popExpect(ValType::I64));
            TRY(push(ValType::I32));
            break;

        case Opcode::I32TruncF32S:
        case Opcode::I32TruncF32U:
            TRY(popExpect(ValType::F32));
            TRY(push(ValType::I32));
            break;

        case Opcode::I32TruncF64S:
        case Opcode::I32TruncF64U:
            TRY(popExpect(ValType::F64));
            TRY(push(ValType::I32));
            break;

        case Opcode::I64ExtendI32S:
        case Opcode::I64ExtendI32U:
            TRY(popExpect(ValType::I32));
            TRY(push(ValType::I64));
            break;

        case Opcode::I64TruncF32S:
        case Opcode::I64TruncF32U:
            TRY(popExpect(ValType::F32));
            TRY(push(ValType::I64));
            break;

        case Opcode::I64TruncF64S:
        case Opcode::I64TruncF64U:
            TRY(popExpect(ValType::F64));
            TRY(push(ValType::I64));
            break;

        case Opcode::F32ConvertI32S:
        case Opcode::F32ConvertI32U:
            TRY(popExpect(ValType::I32));
            TRY(push(ValType::F32));
            break;

        case Opcode::F32ConvertI64S:
        case Opcode::F32ConvertI64U:
            TRY(popExpect(ValType::I64));
            TRY(push(ValType::F32));
            break;

        case Opcode::F32DemoteF64:
            TRY(popExpect(ValType::F64));
            TRY(push(ValType::F32));
            break;

        case Opcode::F64ConvertI32S:
        case Opcode::F64ConvertI32U:
            TRY(popExpect(ValType::I32));
            TRY(push(ValType::F64));
            break;

        case Opcode::F64ConvertI64S:
        case Opcode::F64ConvertI64U:
            TRY(popExpect(ValType::I64));
            TRY(push(ValType::F64));
            break;

        case Opcode::F64PromoteF32:
            TRY(popExpect(ValType::F32));
            TRY(push(ValType::F64));
            break;

        case Opcode::I32ReinterpretF32:
            TRY(popExpect(ValType::F32));
            TRY(push(ValType::I32));
            break;

        case Opcode::I64ReinterpretF64:
            TRY(popExpect(ValType::F64));
            TRY(push(ValType::I64));
            break;

        case Opcode::F32ReinterpretI32:
            TRY(popExpect(ValType::I32));
            TRY(push(ValType::F32));
            break;

        case Opcode::F64ReinterpretI64:
            TRY(popExpect(ValType::I64));
            TRY(push(ValType::F64));
            break;

        // Sign extension
        case Opcode::I32Extend8S:
        case Opcode::I32Extend16S:
            TRY(popExpect(ValType::I32));
            TRY(push(ValType::I32));
            break;

        case Opcode::I64Extend8S:
        case Opcode::I64Extend16S:
        case Opcode::I64Extend32S:
            TRY(popExpect(ValType::I64));
            TRY(push(ValType::I64));
            break;

        default:
            return Error(ErrorCode::InvalidOpcode, "unknown opcode");
    }

    return Result<void>();
}

Result<void> TypeChecker::checkBr(uint32_t depth) {
    if (depth >= control_.size()) {
        return Error(ErrorCode::InvalidBranchTarget, "invalid branch depth");
    }

    ControlFrame& target = getLabel(depth);
    const std::vector<ValType>& label_types =
        target.kind == ControlFrame::Kind::Loop ? target.type.params : target.type.results;

    // Pop and check label types
    for (size_t i = label_types.size(); i > 0; --i) {
        TRY(popExpect(label_types[i - 1]));
    }

    // Push them back (they're consumed by the branch)
    for (ValType t : label_types) {
        TRY(push(t));
    }

    return Result<void>();
}

Result<void> TypeChecker::checkBrTable(const BrTableImm& br_table) {
    // All targets must have same arity
    if (br_table.default_label >= control_.size()) {
        return Error(ErrorCode::InvalidBranchTarget, "invalid default branch");
    }

    for (uint32_t label : br_table.labels) {
        if (label >= control_.size()) {
            return Error(ErrorCode::InvalidBranchTarget, "invalid branch table entry");
        }
    }

    TRY(checkBr(br_table.default_label));
    return Result<void>();
}

Result<void> TypeChecker::checkCall(uint32_t func_idx) {
    const FuncType* type = module_.getFuncType(func_idx);
    if (!type) {
        return Error(ErrorCode::UndefinedFunction, "undefined function");
    }

    // Pop parameters
    for (size_t i = type->params.size(); i > 0; --i) {
        TRY(popExpect(type->params[i - 1]));
    }

    // Push results
    for (ValType t : type->results) {
        TRY(push(t));
    }

    return Result<void>();
}

Result<void> TypeChecker::checkCallIndirect(uint32_t type_idx) {
    if (type_idx >= module_.types.size()) {
        return Error(ErrorCode::UndefinedType, "undefined type");
    }

    const FuncType& type = module_.types[type_idx];

    // Pop parameters
    for (size_t i = type.params.size(); i > 0; --i) {
        TRY(popExpect(type.params[i - 1]));
    }

    // Push results
    for (ValType t : type.results) {
        TRY(push(t));
    }

    return Result<void>();
}

}  // namespace asmwasm
