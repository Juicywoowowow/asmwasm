#pragma once

#include <cstdint>
#include <variant>
#include <string>
#include <vector>

namespace asmwasm {

enum class ValType : uint8_t {
    I32 = 0x7F,
    I64 = 0x7E,
    F32 = 0x7D,
    F64 = 0x7C,
};

struct Value {
    std::variant<int32_t, int64_t, float, double> data;

    static Value i32(int32_t v) { return Value{v}; }
    static Value i64(int64_t v) { return Value{v}; }
    static Value f32(float v) { return Value{v}; }
    static Value f64(double v) { return Value{v}; }

    ValType type() const {
        if (std::holds_alternative<int32_t>(data)) return ValType::I32;
        if (std::holds_alternative<int64_t>(data)) return ValType::I64;
        if (std::holds_alternative<float>(data)) return ValType::F32;
        return ValType::F64;
    }

    int32_t as_i32() const { return std::get<int32_t>(data); }
    int64_t as_i64() const { return std::get<int64_t>(data); }
    float as_f32() const { return std::get<float>(data); }
    double as_f64() const { return std::get<double>(data); }
};

}  // namespace asmwasm
