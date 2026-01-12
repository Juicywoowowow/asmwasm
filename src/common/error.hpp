#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace asmwasm {

enum class ErrorCode {
    None = 0,

    // Parse errors
    InvalidMagic,
    InvalidVersion,
    UnexpectedEnd,
    InvalidSection,
    InvalidSectionOrder,
    InvalidType,
    InvalidOpcode,
    InvalidLEB128,
    InvalidUTF8,

    // Validation errors
    TypeMismatch,
    UndefinedFunction,
    UndefinedType,
    UndefinedLocal,
    UndefinedGlobal,
    UndefinedMemory,
    UndefinedTable,
    InvalidAlignment,
    ImmutableGlobal,
    StackUnderflow,
    StackOverflow,
    UnreachableCode,
    InvalidBranchTarget,
    ExpectedI32,

    // Runtime errors
    Unreachable,
    OutOfBounds,
    IndirectCallTypeMismatch,
    IntegerDivideByZero,
    IntegerOverflow,
    InvalidConversionToInteger,
    StackExhaustion,
    OutOfMemory,

    // JIT errors
    JITAllocationFailed,
    JITCompilationFailed,
};

struct Error {
    ErrorCode code;
    std::string message;
    uint32_t offset;  // Byte offset in WASM binary (if applicable)

    Error() : code(ErrorCode::None), offset(0) {}
    Error(ErrorCode c, std::string msg, uint32_t off = 0)
        : code(c), message(std::move(msg)), offset(off) {}

    static Error parse(std::string_view msg, uint32_t offset = 0) {
        return Error(ErrorCode::InvalidSection, std::string(msg), offset);
    }

    static Error validation(std::string_view msg, uint32_t offset = 0) {
        return Error(ErrorCode::TypeMismatch, std::string(msg), offset);
    }

    static Error runtime(ErrorCode code, std::string_view msg) {
        return Error(code, std::string(msg), 0);
    }

    bool ok() const { return code == ErrorCode::None; }
    explicit operator bool() const { return !ok(); }
};

}  // namespace asmwasm
