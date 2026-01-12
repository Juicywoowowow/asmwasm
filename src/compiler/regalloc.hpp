#pragma once

#include "codegen/arm64/registers.hpp"
#include "common/types.hpp"
#include <cstdint>
#include <vector>

namespace asmwasm::compiler {

// Simple stack-based register allocator
// Maps WASM operand stack to ARM64 registers with spilling

class RegisterAllocator {
public:
    RegisterAllocator();

    // Push a value onto the operand stack
    void push(ValType type);

    // Pop a value and get its location
    arm64::GPR popToGPR();
    arm64::FPR popToFPR();

    // Peek at stack top without popping
    bool topIsGPR() const;
    bool topIsFPR() const;

    // Get a scratch register
    arm64::GPR allocScratchGPR();
    arm64::FPR allocScratchFPR();
    void freeScratchGPR(arm64::GPR r);
    void freeScratchFPR(arm64::FPR r);

    // Local variable allocation
    arm64::GPR getLocalGPR(uint32_t local_idx);
    arm64::FPR getLocalFPR(uint32_t local_idx);
    int32_t getLocalSpillSlot(uint32_t local_idx);
    bool localInRegister(uint32_t local_idx) const;

    // Setup for a function
    void setupLocals(const std::vector<ValType>& locals);

    // Stack height
    size_t stackHeight() const { return stack_.size(); }

    // Save/restore stack state (for control flow)
    struct StackState {
        size_t height;
    };
    StackState saveState() const;
    void restoreState(const StackState& state);

    // Spill all registers (before calls, etc.)
    void spillAll();

    // Frame info
    size_t frameSize() const { return frame_size_; }
    const std::vector<arm64::GPR>& savedGPRs() const { return saved_gprs_; }

private:
    struct StackEntry {
        ValType type;
        bool in_register;
        union {
            arm64::GPR gpr;
            arm64::FPR fpr;
            int32_t spill_slot;
        };
    };

    struct LocalEntry {
        ValType type;
        bool in_register;
        union {
            arm64::GPR gpr;
            arm64::FPR fpr;
        };
        int32_t spill_slot;
    };

    std::vector<StackEntry> stack_;
    std::vector<LocalEntry> locals_;

    std::vector<arm64::GPR> free_gprs_;
    std::vector<arm64::FPR> free_fprs_;
    std::vector<arm64::GPR> saved_gprs_;

    int32_t next_spill_slot_ = 0;
    size_t frame_size_ = 0;

    arm64::GPR allocGPR();
    arm64::FPR allocFPR();
    void freeGPR(arm64::GPR r);
    void freeFPR(arm64::FPR r);
};

}  // namespace asmwasm::compiler
