#pragma once

#include "codegen/arm64/emitter.hpp"
#include "codegen/arm64/registers.hpp"
#include "common/types.hpp"
#include <vector>

namespace asmwasm::compiler {

// Manages the operand stack during compilation
// Maps WASM's stack-based operations to ARM64 registers

struct StackValue {
    ValType type;
    bool in_register;

    arm64::GPR gpr;
    arm64::FPR fpr;
    int32_t spill_offset;  // From frame pointer
};

class StackManager {
public:
    explicit StackManager(arm64::Emitter& emitter);

    // Push a value that's already in a register
    void pushGPR(arm64::GPR reg, ValType type);
    void pushFPR(arm64::FPR reg, ValType type);

    // Push a constant
    void pushConstI32(int32_t val);
    void pushConstI64(int64_t val);
    void pushConstF32(float val);
    void pushConstF64(double val);

    // Pop to a specific register
    arm64::GPR popToGPR();
    arm64::FPR popToFPR();

    // Pop and discard
    void drop();

    // Peek at type
    ValType peekType() const;
    size_t height() const { return stack_.size(); }

    // For control flow - save/restore stack state
    size_t mark() const { return stack_.size(); }
    void truncate(size_t height);

    // Spill all values to memory
    void spillAll();

    // Get scratch register
    arm64::GPR getScratchGPR();
    arm64::FPR getScratchFPR();
    void releaseScratch(arm64::GPR r);
    void releaseScratch(arm64::FPR r);

private:
    arm64::Emitter& emitter_;
    std::vector<StackValue> stack_;

    std::vector<arm64::GPR> free_gprs_;
    std::vector<arm64::FPR> free_fprs_;

    int32_t next_spill_offset_ = 200;  // Positive offset in spill region

    arm64::GPR allocGPR();
    arm64::FPR allocFPR();
};

}  // namespace asmwasm::compiler
