#pragma once

#include "common/types.hpp"
#include <cstdint>
#include <cstring>
#include <variant>

namespace asmwasm {

// Runtime value for function arguments and returns
struct Value {
    std::variant<int32_t, int64_t, float, double> data;

    static Value i32(int32_t v) { return Value{{v}}; }
    static Value i64(int64_t v) { return Value{{v}}; }
    static Value f32(float v) { return Value{{v}}; }
    static Value f64(double v) { return Value{{v}}; }

    ValType type() const {
        if (std::holds_alternative<int32_t>(data)) return ValType::I32;
        if (std::holds_alternative<int64_t>(data)) return ValType::I64;
        if (std::holds_alternative<float>(data)) return ValType::F32;
        return ValType::F64;
    }

    int32_t asI32() const { return std::get<int32_t>(data); }
    int64_t asI64() const { return std::get<int64_t>(data); }
    float asF32() const { return std::get<float>(data); }
    double asF64() const { return std::get<double>(data); }

    uint64_t toRaw() const {
        uint64_t raw = 0;
        std::visit([&raw](auto&& val) {
            std::memcpy(&raw, &val, sizeof(val));
        }, data);
        return raw;
    }

    static Value fromRaw(ValType type, uint64_t raw) {
        Value v;
        switch (type) {
            case ValType::I32:
                v.data = static_cast<int32_t>(raw);
                break;
            case ValType::I64:
                v.data = static_cast<int64_t>(raw);
                break;
            case ValType::F32: {
                float f;
                uint32_t bits = static_cast<uint32_t>(raw);
                std::memcpy(&f, &bits, sizeof(float));
                v.data = f;
                break;
            }
            case ValType::F64: {
                double d;
                std::memcpy(&d, &raw, sizeof(double));
                v.data = d;
                break;
            }
        }
        return v;
    }
};

}  // namespace asmwasm
