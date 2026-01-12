#pragma once

#include "binary/module.hpp"
#include "compiler/compiler.hpp"
#include "runtime/memory.hpp"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace asmwasm {

// Runtime instance of a compiled WebAssembly module
class Instance {
public:
    Instance(Module module, compiler::CompiledModule compiled);
    ~Instance();

    Instance(Instance&&) noexcept;
    Instance& operator=(Instance&&) noexcept;

    // Check if export exists
    bool hasExport(std::string_view name) const;

    // Get exported function names
    std::vector<std::string> exportedFunctions() const;

    // Get memory base pointer (for JIT code)
    uint8_t* memoryBase() { return memory_ ? memory_->base() : nullptr; }
    size_t memorySize() { return memory_ ? memory_->size() : 0; }

    // Get compiled function by index
    void* getCompiledFunc(uint32_t func_idx) const;

    // Get compiled function info (code pointer and size)
    std::pair<void*, size_t> getCompiledFuncInfo(uint32_t func_idx) const;

    // Get function type
    const FuncType* getFuncType(uint32_t func_idx) const;

    // Find export
    const Export* findExport(std::string_view name) const;

    // Module reference
    const Module& module() const { return module_; }

    // Instance data pointer (passed to JIT code)
    struct InstanceData {
        uint8_t* memory_base;   // offset 0
        size_t memory_size;     // offset 8
        void* table_base;       // offset 16
        size_t table_size;      // offset 24
        void* globals;          // offset 32
        void** functions;       // offset 40 - function pointer table
    };

    InstanceData* data() { return &data_; }

private:
    Module module_;
    compiler::CompiledModule compiled_;
    std::unique_ptr<LinearMemory> memory_;
    std::vector<uint64_t> globals_;  // All globals stored as 64-bit
    std::vector<void*> functions_;   // Function pointer table
    InstanceData data_;

    void initializeMemory();
    void initializeGlobals();
    void initializeData();
};

}  // namespace asmwasm
