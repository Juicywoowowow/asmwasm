#pragma once

#include "binary/opcodes.hpp"
#include "common/types.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace asmwasm {

// Memory argument for load/store instructions
struct MemArg {
    uint32_t align;
    uint32_t offset;
};

// Branch table immediate
struct BrTableImm {
    std::vector<uint32_t> labels;
    uint32_t default_label;
};

// Instruction with immediate values
struct Instruction {
    Opcode opcode;

    // Immediate value depends on opcode
    std::variant<
        std::monostate,     // No immediate
        int32_t,            // i32.const, block types, indices
        int64_t,            // i64.const
        float,              // f32.const
        double,             // f64.const
        uint32_t,           // Unsigned indices
        MemArg,             // Memory operations
        BrTableImm          // br_table
    > immediate;

    Instruction() : opcode(Opcode::Nop) {}
    explicit Instruction(Opcode op) : opcode(op) {}

    template<typename T>
    Instruction(Opcode op, T imm) : opcode(op), immediate(std::move(imm)) {}
};

// Expression is a sequence of instructions
using Expression = std::vector<Instruction>;

// Local variable declaration in code section
struct LocalDecl {
    uint32_t count;
    ValType type;
};

// Function code (body)
struct FuncCode {
    std::vector<LocalDecl> locals;
    Expression body;

    // Expanded locals for easier access
    std::vector<ValType> expandedLocals() const {
        std::vector<ValType> result;
        for (const auto& local : locals) {
            for (uint32_t i = 0; i < local.count; ++i) {
                result.push_back(local.type);
            }
        }
        return result;
    }
};

// Data segment
struct DataSegment {
    uint32_t memory_idx;
    Expression offset;          // Constant expression for offset
    std::vector<uint8_t> data;
};

// Element segment (for tables)
struct ElementSegment {
    uint32_t table_idx;
    Expression offset;          // Constant expression for offset
    std::vector<uint32_t> func_indices;
};

// Global variable definition
struct GlobalDef {
    GlobalType type;
    Expression init;            // Constant expression for initializer
};

// Complete WASM Module
struct Module {
    // Type section (1)
    std::vector<FuncType> types;

    // Import section (2)
    std::vector<Import> imports;

    // Function section (3) - just type indices
    std::vector<uint32_t> func_type_indices;

    // Table section (4)
    std::vector<TableType> tables;

    // Memory section (5)
    std::vector<MemoryType> memories;

    // Global section (6)
    std::vector<GlobalDef> globals;

    // Export section (7)
    std::vector<Export> exports;

    // Start section (8)
    std::optional<uint32_t> start_func;

    // Element section (9)
    std::vector<ElementSegment> elements;

    // Code section (10)
    std::vector<FuncCode> codes;

    // Data section (11)
    std::vector<DataSegment> data;

    // Helper: get total function count (imports + defined)
    uint32_t funcCount() const {
        uint32_t import_funcs = 0;
        for (const auto& imp : imports) {
            if (imp.kind == ExternalKind::Function) {
                import_funcs++;
            }
        }
        return import_funcs + static_cast<uint32_t>(func_type_indices.size());
    }

    // Helper: get function type by function index
    const FuncType* getFuncType(uint32_t func_idx) const {
        uint32_t import_funcs = 0;
        for (const auto& imp : imports) {
            if (imp.kind == ExternalKind::Function) {
                if (import_funcs == func_idx) {
                    if (imp.index < types.size()) {
                        return &types[imp.index];
                    }
                    return nullptr;
                }
                import_funcs++;
            }
        }
        uint32_t local_idx = func_idx - import_funcs;
        if (local_idx < func_type_indices.size()) {
            uint32_t type_idx = func_type_indices[local_idx];
            if (type_idx < types.size()) {
                return &types[type_idx];
            }
        }
        return nullptr;
    }

    // Helper: find export by name
    const Export* findExport(std::string_view name) const {
        for (const auto& exp : exports) {
            if (exp.name == name) {
                return &exp;
            }
        }
        return nullptr;
    }
};

}  // namespace asmwasm
