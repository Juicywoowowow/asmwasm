#pragma once

#include "binary/parser.hpp"
#include "common/result.hpp"
#include "compiler/compiler.hpp"
#include "runtime/instance.hpp"
#include "runtime/jit_memory.hpp"
#include "validation/validator.hpp"
#include "vm/value.hpp"
#include <memory>
#include <vector>

namespace asmwasm {

class Engine {
public:
    Engine();
    ~Engine();

    // Load and instantiate a WASM module
    Result<std::unique_ptr<Instance>> instantiate(const uint8_t* data, size_t size);

    // Invoke an exported function
    Result<std::vector<Value>> invoke(Instance& instance,
                                      std::string_view func_name,
                                      const std::vector<Value>& args);

private:
    std::unique_ptr<JITMemoryRegion> jit_memory_;
    std::unique_ptr<compiler::Compiler> compiler_;
    Parser parser_;
    Validator validator_;

    Result<std::vector<Value>> invokeFunc(Instance& instance,
                                          uint32_t func_idx,
                                          const std::vector<Value>& args);
};

}  // namespace asmwasm
