#include "compiler/ir.hpp"

namespace asmwasm::compiler {

IRType toIRType(ValType vt) {
    switch (vt) {
        case ValType::I32: return IRType::I32;
        case ValType::I64: return IRType::I64;
        case ValType::F32: return IRType::F32;
        case ValType::F64: return IRType::F64;
    }
    return IRType::Void;
}

}  // namespace asmwasm::compiler
