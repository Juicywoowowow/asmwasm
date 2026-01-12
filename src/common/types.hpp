#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace asmwasm {

enum class ValType : uint8_t {
    I32 = 0x7F,
    I64 = 0x7E,
    F32 = 0x7D,
    F64 = 0x7C,
};

inline const char* valTypeName(ValType type) {
    switch (type) {
        case ValType::I32: return "i32";
        case ValType::I64: return "i64";
        case ValType::F32: return "f32";
        case ValType::F64: return "f64";
    }
    return "unknown";
}

inline size_t valTypeSize(ValType type) {
    switch (type) {
        case ValType::I32:
        case ValType::F32:
            return 4;
        case ValType::I64:
        case ValType::F64:
            return 8;
    }
    return 0;
}

inline bool isIntegerType(ValType type) {
    return type == ValType::I32 || type == ValType::I64;
}

inline bool isFloatType(ValType type) {
    return type == ValType::F32 || type == ValType::F64;
}

struct FuncType {
    std::vector<ValType> params;
    std::vector<ValType> results;

    bool operator==(const FuncType& other) const {
        return params == other.params && results == other.results;
    }

    bool operator!=(const FuncType& other) const {
        return !(*this == other);
    }
};

struct Limits {
    uint32_t min;
    std::optional<uint32_t> max;
};

struct MemoryType {
    Limits limits;
};

struct GlobalType {
    ValType type;
    bool mutable_;
};

struct TableType {
    uint8_t elem_type;  // 0x70 = funcref
    Limits limits;
};

enum class ExternalKind : uint8_t {
    Function = 0,
    Table = 1,
    Memory = 2,
    Global = 3,
};

struct Import {
    std::string module_name;
    std::string field_name;
    ExternalKind kind;
    uint32_t index;  // Type index for functions, or inline type
};

struct Export {
    std::string name;
    ExternalKind kind;
    uint32_t index;
};

constexpr uint8_t WASM_MAGIC[] = {0x00, 0x61, 0x73, 0x6D};
constexpr uint8_t WASM_VERSION[] = {0x01, 0x00, 0x00, 0x00};

enum class SectionId : uint8_t {
    Custom = 0,
    Type = 1,
    Import = 2,
    Function = 3,
    Table = 4,
    Memory = 5,
    Global = 6,
    Export = 7,
    Start = 8,
    Element = 9,
    Code = 10,
    Data = 11,
    DataCount = 12,
};

}  // namespace asmwasm
