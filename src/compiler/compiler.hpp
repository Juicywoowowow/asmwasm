#pragma once

#include "binary/module.hpp"
#include "codegen/arm64/emitter.hpp"
#include "common/result.hpp"
#include "runtime/jit_memory.hpp"
#include <cstdint>
#include <vector>

namespace asmwasm::compiler {

// Compiled function entry point
using CompiledFunc = void* (*)(void* instance, void* memory, void* args, void* results);

// Compiled function info
struct CompiledFunction {
    void* code;
    size_t code_size;
    uint32_t func_idx;
};

// Compiled module
struct CompiledModule {
    std::vector<CompiledFunction> functions;
};

// Main compiler
class Compiler {
public:
    Compiler(JITMemoryRegion& jit_memory);

    Result<CompiledModule> compile(const Module& module);

private:
    JITMemoryRegion& jit_memory_;

    Result<CompiledFunction> compileFunction(const Module& module, uint32_t func_idx);
};

}  // namespace asmwasm::compiler
