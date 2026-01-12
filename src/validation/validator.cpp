#include "validation/validator.hpp"
#include "validation/type_checker.hpp"
#include "validation/constraints.hpp"

namespace asmwasm {

Result<void> Validator::validate(const Module& module) {
    TRY(validateTypes(module));
    TRY(validateImports(module));
    TRY(validateFunctions(module));
    TRY(validateTables(module));
    TRY(validateMemories(module));
    TRY(validateGlobals(module));
    TRY(validateExports(module));
    TRY(validateStart(module));
    TRY(validateElements(module));
    TRY(validateCode(module));
    TRY(validateData(module));
    return Result<void>();
}

Result<void> Validator::validateTypes(const Module& module) {
    if (module.types.size() > ValidationConstraints::MAX_TYPES) {
        return Error(ErrorCode::TypeMismatch, "too many types");
    }

    for (const auto& type : module.types) {
        if (type.params.size() > ValidationConstraints::MAX_PARAMS) {
            return Error(ErrorCode::TypeMismatch, "too many parameters");
        }
        if (type.results.size() > ValidationConstraints::MAX_RESULTS) {
            return Error(ErrorCode::TypeMismatch, "too many results");
        }
    }

    return Result<void>();
}

Result<void> Validator::validateImports(const Module& module) {
    if (module.imports.size() > ValidationConstraints::MAX_IMPORTS) {
        return Error(ErrorCode::TypeMismatch, "too many imports");
    }

    for (const auto& import : module.imports) {
        if (import.kind == ExternalKind::Function) {
            if (import.index >= module.types.size()) {
                return Error(ErrorCode::UndefinedType, "import type index out of bounds");
            }
        }
    }

    return Result<void>();
}

Result<void> Validator::validateFunctions(const Module& module) {
    if (module.func_type_indices.size() > ValidationConstraints::MAX_FUNCTIONS) {
        return Error(ErrorCode::TypeMismatch, "too many functions");
    }

    for (uint32_t type_idx : module.func_type_indices) {
        if (type_idx >= module.types.size()) {
            return Error(ErrorCode::UndefinedType, "function type index out of bounds");
        }
    }

    return Result<void>();
}

Result<void> Validator::validateTables(const Module& module) {
    // MVP: at most one table
    uint32_t table_count = static_cast<uint32_t>(module.tables.size());
    for (const auto& imp : module.imports) {
        if (imp.kind == ExternalKind::Table) table_count++;
    }

    if (table_count > 1) {
        return Error(ErrorCode::TypeMismatch, "multiple tables not supported in MVP");
    }

    return Result<void>();
}

Result<void> Validator::validateMemories(const Module& module) {
    // MVP: at most one memory
    uint32_t memory_count = static_cast<uint32_t>(module.memories.size());
    for (const auto& imp : module.imports) {
        if (imp.kind == ExternalKind::Memory) memory_count++;
    }

    if (memory_count > 1) {
        return Error(ErrorCode::TypeMismatch, "multiple memories not supported in MVP");
    }

    for (const auto& mem : module.memories) {
        if (mem.limits.min > ValidationConstraints::MAX_MEMORY_PAGES) {
            return Error(ErrorCode::TypeMismatch, "memory minimum too large");
        }
        if (mem.limits.max && *mem.limits.max > ValidationConstraints::MAX_MEMORY_PAGES) {
            return Error(ErrorCode::TypeMismatch, "memory maximum too large");
        }
        if (mem.limits.max && *mem.limits.max < mem.limits.min) {
            return Error(ErrorCode::TypeMismatch, "memory maximum less than minimum");
        }
    }

    return Result<void>();
}

Result<void> Validator::validateGlobals(const Module& module) {
    if (module.globals.size() > ValidationConstraints::MAX_GLOBALS) {
        return Error(ErrorCode::TypeMismatch, "too many globals");
    }

    return Result<void>();
}

Result<void> Validator::validateExports(const Module& module) {
    if (module.exports.size() > ValidationConstraints::MAX_EXPORTS) {
        return Error(ErrorCode::TypeMismatch, "too many exports");
    }

    // Check for duplicate export names
    for (size_t i = 0; i < module.exports.size(); ++i) {
        for (size_t j = i + 1; j < module.exports.size(); ++j) {
            if (module.exports[i].name == module.exports[j].name) {
                return Error(ErrorCode::TypeMismatch, "duplicate export name");
            }
        }
    }

    // Check export indices
    for (const auto& exp : module.exports) {
        switch (exp.kind) {
            case ExternalKind::Function:
                if (exp.index >= module.funcCount()) {
                    return Error(ErrorCode::UndefinedFunction, "export function index out of bounds");
                }
                break;
            case ExternalKind::Table:
                // Tables not fully implemented in validation
                break;
            case ExternalKind::Memory:
                if (module.memories.empty()) {
                    return Error(ErrorCode::UndefinedMemory, "no memory to export");
                }
                break;
            case ExternalKind::Global:
                if (exp.index >= module.globals.size()) {
                    return Error(ErrorCode::UndefinedGlobal, "export global index out of bounds");
                }
                break;
        }
    }

    return Result<void>();
}

Result<void> Validator::validateStart(const Module& module) {
    if (module.start_func) {
        if (*module.start_func >= module.funcCount()) {
            return Error(ErrorCode::UndefinedFunction, "start function index out of bounds");
        }

        const FuncType* type = module.getFuncType(*module.start_func);
        if (type && (!type->params.empty() || !type->results.empty())) {
            return Error(ErrorCode::TypeMismatch, "start function must have no params or results");
        }
    }

    return Result<void>();
}

Result<void> Validator::validateElements(const Module& module) {
    if (module.elements.size() > ValidationConstraints::MAX_ELEMENT_SEGMENTS) {
        return Error(ErrorCode::TypeMismatch, "too many element segments");
    }

    for (const auto& elem : module.elements) {
        for (uint32_t func_idx : elem.func_indices) {
            if (func_idx >= module.funcCount()) {
                return Error(ErrorCode::UndefinedFunction, "element function index out of bounds");
            }
        }
    }

    return Result<void>();
}

Result<void> Validator::validateCode(const Module& module) {
    if (module.codes.size() != module.func_type_indices.size()) {
        return Error(ErrorCode::TypeMismatch, "code count mismatch");
    }

    // Count imported functions
    uint32_t import_funcs = 0;
    for (const auto& imp : module.imports) {
        if (imp.kind == ExternalKind::Function) import_funcs++;
    }

    // Type-check each function
    for (size_t i = 0; i < module.codes.size(); ++i) {
        uint32_t func_idx = import_funcs + static_cast<uint32_t>(i);
        TypeChecker checker(module, func_idx);
        TRY(checker.check());
    }

    return Result<void>();
}

Result<void> Validator::validateData(const Module& module) {
    if (module.data.size() > ValidationConstraints::MAX_DATA_SEGMENTS) {
        return Error(ErrorCode::TypeMismatch, "too many data segments");
    }

    for (const auto& data : module.data) {
        if (data.memory_idx != 0) {
            return Error(ErrorCode::UndefinedMemory, "invalid memory index in data segment");
        }
        if (module.memories.empty()) {
            return Error(ErrorCode::UndefinedMemory, "data segment without memory");
        }
    }

    return Result<void>();
}

}  // namespace asmwasm
