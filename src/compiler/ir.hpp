#pragma once

#include "common/types.hpp"
#include <cstdint>
#include <vector>

namespace asmwasm::compiler {

// Simple intermediate representation for WASM functions
// We use a minimal IR - mostly just flattened instructions with explicit operands

enum class IROp {
    // Constants
    ConstI32,
    ConstI64,
    ConstF32,
    ConstF64,

    // Local/Global access
    GetLocal,
    SetLocal,
    TeeLocal,
    GetGlobal,
    SetGlobal,

    // Memory
    Load,
    Store,
    MemorySize,
    MemoryGrow,

    // Arithmetic
    Add, Sub, Mul, DivS, DivU, RemS, RemU,
    And, Or, Xor, Shl, ShrS, ShrU, Rotl, Rotr,
    Clz, Ctz, Popcnt,

    // Float arithmetic
    FAdd, FSub, FMul, FDiv,
    FAbs, FNeg, FCeil, FFloor, FTrunc, FNearest, FSqrt,
    FMin, FMax, FCopysign,

    // Comparison
    Eqz,
    Eq, Ne, LtS, LtU, GtS, GtU, LeS, LeU, GeS, GeU,
    FEq, FNe, FLt, FGt, FLe, FGe,

    // Conversion
    Wrap, ExtendS, ExtendU,
    TruncS, TruncU,
    Convert, Demote, Promote,
    Reinterpret,
    SignExtend8, SignExtend16, SignExtend32,

    // Control flow
    Block,
    Loop,
    If,
    Else,
    End,
    Br,
    BrIf,
    BrTable,
    Return,
    Call,
    CallIndirect,

    // Stack
    Drop,
    Select,

    // Special
    Unreachable,
    Nop,
};

// Value type for IR operands
enum class IRType {
    I32,
    I64,
    F32,
    F64,
    Void,
};

IRType toIRType(ValType vt);

// IR Instruction
struct IRInstr {
    IROp op;
    IRType type;

    // Immediate value
    union {
        int32_t i32;
        int64_t i64;
        float f32;
        double f64;
        uint32_t idx;        // For locals, globals, functions
        struct {
            uint32_t align;
            uint32_t offset;
        } memarg;
    } imm;

    // For br_table
    std::vector<uint32_t> br_targets;
    uint32_t br_default;

    // Block type for control instructions
    int32_t block_type;

    IRInstr() : op(IROp::Nop), type(IRType::Void) {
        imm.i64 = 0;
        block_type = 0;
        br_default = 0;
    }

    static IRInstr constI32(int32_t val) {
        IRInstr i; i.op = IROp::ConstI32; i.type = IRType::I32; i.imm.i32 = val; return i;
    }
    static IRInstr constI64(int64_t val) {
        IRInstr i; i.op = IROp::ConstI64; i.type = IRType::I64; i.imm.i64 = val; return i;
    }
    static IRInstr constF32(float val) {
        IRInstr i; i.op = IROp::ConstF32; i.type = IRType::F32; i.imm.f32 = val; return i;
    }
    static IRInstr constF64(double val) {
        IRInstr i; i.op = IROp::ConstF64; i.type = IRType::F64; i.imm.f64 = val; return i;
    }
};

// IR Function
struct IRFunction {
    std::vector<ValType> params;
    std::vector<ValType> results;
    std::vector<ValType> locals;  // Includes params
    std::vector<IRInstr> code;
};

}  // namespace asmwasm::compiler
