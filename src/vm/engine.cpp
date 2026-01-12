#include "vm/engine.hpp"
#include <cstring>

namespace asmwasm {

Engine::Engine() {
    jit_memory_ = std::make_unique<JITMemoryRegion>();
    compiler_ = std::make_unique<compiler::Compiler>(*jit_memory_);
}

Engine::~Engine() = default;

Result<std::unique_ptr<Instance>> Engine::instantiate(const uint8_t* data, size_t size) {
    // Parse module
    auto parse_result = parser_.parse(data, size);
    if (!parse_result.ok()) {
        return parse_result.error();
    }

    Module module = std::move(*parse_result);

    // Validate module
    auto validate_result = validator_.validate(module);
    if (!validate_result.ok()) {
        return validate_result.error();
    }

    // Compile module
    auto compile_result = compiler_->compile(module);
    if (!compile_result.ok()) {
        return compile_result.error();
    }

    compiler::CompiledModule compiled = std::move(*compile_result);

    // Create instance
    auto instance = std::make_unique<Instance>(std::move(module), std::move(compiled));

    return instance;
}

Result<std::vector<Value>> Engine::invoke(Instance& instance,
                                          std::string_view func_name,
                                          const std::vector<Value>& args) {
    // Find export
    const Export* exp = instance.findExport(func_name);
    if (!exp) {
        return Error(ErrorCode::UndefinedFunction,
                    std::string("export not found: ") + std::string(func_name));
    }

    if (exp->kind != ExternalKind::Function) {
        return Error(ErrorCode::TypeMismatch, "export is not a function");
    }

    return invokeFunc(instance, exp->index, args);
}

Result<std::vector<Value>> Engine::invokeFunc(Instance& instance,
                                              uint32_t func_idx,
                                              const std::vector<Value>& args) {
    // Get function type
    const FuncType* func_type = instance.getFuncType(func_idx);
    if (!func_type) {
        return Error(ErrorCode::UndefinedFunction, "undefined function");
    }

    // Validate argument count
    if (args.size() != func_type->params.size()) {
        return Error(ErrorCode::TypeMismatch, "argument count mismatch");
    }

    // Get compiled function
    void* code = instance.getCompiledFunc(func_idx);
    if (!code) {
        return Error(ErrorCode::JITCompilationFailed, "function not compiled");
    }

    // Prepare arguments
    // Our calling convention:
    // X0 = instance data pointer
    // X1-X7 = integer arguments
    // V0-V7 = float arguments
    // Return in X0 (integer) or V0 (float)

    uint64_t int_args[8] = {0};
    double fp_args[8] = {0};
    size_t int_idx = 0;
    size_t fp_idx = 0;

    for (size_t i = 0; i < args.size(); ++i) {
        const Value& arg = args[i];
        if (isIntegerType(arg.type())) {
            if (int_idx < 8) {
                int_args[int_idx++] = arg.toRaw();
            }
        } else {
            if (fp_idx < 8) {
                if (arg.type() == ValType::F32) {
                    float f = arg.asF32();
                    std::memcpy(&fp_args[fp_idx++], &f, sizeof(float));
                } else {
                    fp_args[fp_idx++] = arg.asF64();
                }
            }
        }
    }

    // Call the function
    // This is a simplified calling convention - real implementation would
    // use proper assembly trampolines

    using FuncPtr = uint64_t (*)(void*, uint64_t, uint64_t, uint64_t, uint64_t,
                                 uint64_t, uint64_t, uint64_t);
    using FuncPtrFP = double (*)(void*, uint64_t, uint64_t, uint64_t, uint64_t,
                                 uint64_t, uint64_t, uint64_t);

    std::vector<Value> results;
    results.reserve(func_type->results.size());

    Instance::InstanceData* instance_data = instance.data();

    if (func_type->results.empty()) {
        auto fn = reinterpret_cast<FuncPtr>(code);
        fn(instance_data, int_args[0], int_args[1], int_args[2], int_args[3],
           int_args[4], int_args[5], int_args[6]);
    } else {
        ValType result_type = func_type->results[0];

        if (isIntegerType(result_type)) {
            auto fn = reinterpret_cast<FuncPtr>(code);
            uint64_t result = fn(instance_data, int_args[0], int_args[1], int_args[2],
                                 int_args[3], int_args[4], int_args[5], int_args[6]);
            results.push_back(Value::fromRaw(result_type, result));
        } else {
            auto fn = reinterpret_cast<FuncPtrFP>(code);
            double result = fn(instance_data, int_args[0], int_args[1], int_args[2],
                               int_args[3], int_args[4], int_args[5], int_args[6]);
            if (result_type == ValType::F32) {
                results.push_back(Value::f32(static_cast<float>(result)));
            } else {
                results.push_back(Value::f64(result));
            }
        }
    }

    return results;
}

}  // namespace asmwasm
