#include "runtime/instance.hpp"
#include <cstring>

namespace asmwasm {

Instance::Instance(Module module, compiler::CompiledModule compiled)
    : module_(std::move(module)), compiled_(std::move(compiled)) {

    initializeMemory();
    initializeGlobals();
    initializeData();

    // Build function pointer table
    // Total functions = imported functions + defined functions
    uint32_t total_funcs = module_.funcCount();
    functions_.resize(total_funcs, nullptr);

    // Fill in compiled function pointers
    for (const auto& cf : compiled_.functions) {
        if (cf.func_idx < functions_.size()) {
            functions_[cf.func_idx] = cf.code;
        }
    }

    // Setup instance data
    data_.memory_base = memory_ ? memory_->base() : nullptr;
    data_.memory_size = memory_ ? memory_->size() : 0;
    data_.table_base = nullptr;
    data_.table_size = 0;
    data_.globals = globals_.data();
    data_.functions = functions_.data();
}

Instance::~Instance() = default;

Instance::Instance(Instance&&) noexcept = default;
Instance& Instance::operator=(Instance&&) noexcept = default;

void Instance::initializeMemory() {
    if (!module_.memories.empty()) {
        const auto& mem = module_.memories[0];
        uint32_t max_pages = mem.limits.max.value_or(65536);
        memory_ = std::make_unique<LinearMemory>(mem.limits.min, max_pages);
    }
}

void Instance::initializeGlobals() {
    globals_.resize(module_.globals.size());

    for (size_t i = 0; i < module_.globals.size(); ++i) {
        const auto& global = module_.globals[i];

        // Evaluate constant initializer
        if (!global.init.empty()) {
            const auto& instr = global.init[0];
            switch (instr.opcode) {
                case Opcode::I32Const:
                    globals_[i] = static_cast<uint64_t>(
                        static_cast<uint32_t>(std::get<int32_t>(instr.immediate)));
                    break;
                case Opcode::I64Const:
                    globals_[i] = static_cast<uint64_t>(std::get<int64_t>(instr.immediate));
                    break;
                case Opcode::F32Const: {
                    float f = std::get<float>(instr.immediate);
                    uint32_t bits;
                    std::memcpy(&bits, &f, sizeof(float));
                    globals_[i] = bits;
                    break;
                }
                case Opcode::F64Const: {
                    double d = std::get<double>(instr.immediate);
                    uint64_t bits;
                    std::memcpy(&bits, &d, sizeof(double));
                    globals_[i] = bits;
                    break;
                }
                default:
                    globals_[i] = 0;
                    break;
            }
        }
    }
}

void Instance::initializeData() {
    if (!memory_) return;

    for (const auto& segment : module_.data) {
        // Evaluate offset expression
        uint32_t offset = 0;
        if (!segment.offset.empty()) {
            const auto& instr = segment.offset[0];
            if (instr.opcode == Opcode::I32Const) {
                offset = static_cast<uint32_t>(std::get<int32_t>(instr.immediate));
            }
        }

        // Copy data
        if (offset + segment.data.size() <= memory_->size()) {
            std::memcpy(memory_->base() + offset, segment.data.data(), segment.data.size());
        }
    }
}

bool Instance::hasExport(std::string_view name) const {
    return findExport(name) != nullptr;
}

std::vector<std::string> Instance::exportedFunctions() const {
    std::vector<std::string> result;
    for (const auto& exp : module_.exports) {
        if (exp.kind == ExternalKind::Function) {
            result.push_back(exp.name);
        }
    }
    return result;
}

const Export* Instance::findExport(std::string_view name) const {
    for (const auto& exp : module_.exports) {
        if (exp.name == name) {
            return &exp;
        }
    }
    return nullptr;
}

void* Instance::getCompiledFunc(uint32_t func_idx) const {
    // Find in compiled functions
    for (const auto& cf : compiled_.functions) {
        if (cf.func_idx == func_idx) {
            return cf.code;
        }
    }
    return nullptr;
}

std::pair<void*, size_t> Instance::getCompiledFuncInfo(uint32_t func_idx) const {
    for (const auto& cf : compiled_.functions) {
        if (cf.func_idx == func_idx) {
            return {cf.code, cf.code_size};
        }
    }
    return {nullptr, 0};
}

const FuncType* Instance::getFuncType(uint32_t func_idx) const {
    return module_.getFuncType(func_idx);
}

}  // namespace asmwasm
