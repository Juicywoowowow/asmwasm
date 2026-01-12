#pragma once

#include "codegen/arm64/encoder.hpp"
#include "codegen/arm64/registers.hpp"
#include <cstdint>
#include <vector>

namespace asmwasm::arm64 {

// Code emitter - builds ARM64 machine code in a buffer
class Emitter {
public:
    Emitter() = default;

    // Emit single instruction
    void emit(uint32_t instr);

    // Current code size in bytes
    size_t size() const { return code_.size() * 4; }

    // Current offset (instruction count)
    size_t offset() const { return code_.size(); }

    // Get code buffer
    const std::vector<uint32_t>& code() const { return code_; }
    std::vector<uint32_t>& code() { return code_; }

    // Copy code to executable memory
    void copyTo(void* dest) const;

    // Clear buffer
    void clear() { code_.clear(); }

    // Reserve space
    void reserve(size_t count) { code_.reserve(count); }

    // Emit placeholder and return offset for later patching
    size_t emitPlaceholder();

    // Patch instruction at offset
    void patch(size_t offset, uint32_t instr);

    // Patch branch at offset with target offset
    void patchBranch(size_t branch_offset, size_t target_offset);

    // High-level emit methods

    // Load 64-bit immediate into register
    void loadImm64(GPR rd, uint64_t imm);

    // Load 32-bit immediate into register
    void loadImm32(GPR rd, uint32_t imm);

    // Prologue: save frame, allocate stack
    void emitPrologue(size_t frame_size, const std::vector<GPR>& saved_gprs);

    // Epilogue: restore frame, deallocate stack
    void emitEpilogue(size_t frame_size, const std::vector<GPR>& saved_gprs);

private:
    std::vector<uint32_t> code_;
};

}  // namespace asmwasm::arm64
