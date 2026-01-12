#pragma once

#include <array>
#include <cstdint>

namespace asmwasm::arm64 {

// General-purpose registers (64-bit: x0-x30, 32-bit: w0-w30)
enum class GPR : uint8_t {
    X0 = 0, X1, X2, X3, X4, X5, X6, X7,      // Arguments/return (caller-saved)
    X8,                                       // Indirect result location
    X9, X10, X11, X12, X13, X14, X15,        // Temporaries (caller-saved)
    X16,                                      // IP0 - we use for memory base
    X17,                                      // IP1 - we use for memory bound
    X18,                                      // Platform reserved on Apple
    X19, X20, X21, X22, X23, X24, X25, X26, X27, X28,  // Callee-saved
    X29,                                      // Frame pointer (FP)
    X30,                                      // Link register (LR)
    XZR = 31,                                 // Zero register / SP context
};

// Floating-point/SIMD registers
enum class FPR : uint8_t {
    V0 = 0, V1, V2, V3, V4, V5, V6, V7,      // Arguments/return (caller-saved)
    V8, V9, V10, V11, V12, V13, V14, V15,    // Callee-saved (low 64 bits)
    V16, V17, V18, V19, V20, V21, V22, V23,  // Caller-saved
    V24, V25, V26, V27, V28, V29, V30, V31,  // Caller-saved
};

// Condition codes for conditional branches
enum class Cond : uint8_t {
    EQ = 0b0000,   // Equal (Z=1)
    NE = 0b0001,   // Not equal (Z=0)
    CS = 0b0010,   // Carry set / unsigned >= (C=1)
    HS = 0b0010,   // Alias for CS
    CC = 0b0011,   // Carry clear / unsigned < (C=0)
    LO = 0b0011,   // Alias for CC
    MI = 0b0100,   // Minus / negative (N=1)
    PL = 0b0101,   // Plus / positive or zero (N=0)
    VS = 0b0110,   // Overflow (V=1)
    VC = 0b0111,   // No overflow (V=0)
    HI = 0b1000,   // Unsigned > (C=1 && Z=0)
    LS = 0b1001,   // Unsigned <= (C=0 || Z=1)
    GE = 0b1010,   // Signed >= (N=V)
    LT = 0b1011,   // Signed < (N!=V)
    GT = 0b1100,   // Signed > (Z=0 && N=V)
    LE = 0b1101,   // Signed <= (Z=1 || N!=V)
    AL = 0b1110,   // Always
    NV = 0b1111,   // Never (reserved)
};

// Register usage convention for our JIT
struct RegisterConvention {
    // Memory base pointer (linear memory start)
    static constexpr GPR kMemoryBase = GPR::X16;

    // Memory bound (size - 1 for quick bounds check)
    static constexpr GPR kMemoryBound = GPR::X17;

    // Globals base pointer
    static constexpr GPR kGlobalsBase = GPR::X19;

    // Instance pointer (preserved across calls)
    static constexpr GPR kInstancePtr = GPR::X20;

    // Functions table pointer
    static constexpr GPR kFunctionsBase = GPR::X21;

    // Frame pointer
    static constexpr GPR kFramePointer = GPR::X29;

    // Link register
    static constexpr GPR kLinkRegister = GPR::X30;

    // Scratch registers for temporary values
    static constexpr std::array<GPR, 7> kScratchGPR = {
        GPR::X9, GPR::X10, GPR::X11, GPR::X12,
        GPR::X13, GPR::X14, GPR::X15
    };

    // Callee-saved registers for WASM locals
    // (X19=globals, X20=instance, X21=functions are reserved)
    static constexpr std::array<GPR, 7> kLocalGPR = {
        GPR::X22, GPR::X23, GPR::X24, GPR::X25,
        GPR::X26, GPR::X27, GPR::X28
    };

    // Scratch FP registers
    static constexpr std::array<FPR, 8> kScratchFPR = {
        FPR::V16, FPR::V17, FPR::V18, FPR::V19,
        FPR::V20, FPR::V21, FPR::V22, FPR::V23
    };

    // Callee-saved FP registers for WASM locals
    static constexpr std::array<FPR, 8> kLocalFPR = {
        FPR::V8, FPR::V9, FPR::V10, FPR::V11,
        FPR::V12, FPR::V13, FPR::V14, FPR::V15
    };
};

// Get register number (0-31)
inline uint8_t regNum(GPR r) { return static_cast<uint8_t>(r); }
inline uint8_t regNum(FPR r) { return static_cast<uint8_t>(r); }

// Register names for debugging
const char* gprName(GPR r, bool is64bit = true);
const char* fprName(FPR r, bool is64bit = true);

}  // namespace asmwasm::arm64
