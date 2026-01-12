#include "compiler/regalloc.hpp"
#include <algorithm>

namespace asmwasm::compiler {

using namespace arm64;

RegisterAllocator::RegisterAllocator() {
    // Initialize free register pools
    // Use scratch registers for operand stack
    for (auto r : RegisterConvention::kScratchGPR) {
        free_gprs_.push_back(r);
    }
    for (auto r : RegisterConvention::kScratchFPR) {
        free_fprs_.push_back(r);
    }
}

void RegisterAllocator::push(ValType type) {
    StackEntry entry;
    entry.type = type;

    if (isIntegerType(type)) {
        if (!free_gprs_.empty()) {
            entry.in_register = true;
            entry.gpr = allocGPR();
        } else {
            entry.in_register = false;
            entry.spill_slot = next_spill_slot_++;
        }
    } else {
        if (!free_fprs_.empty()) {
            entry.in_register = true;
            entry.fpr = allocFPR();
        } else {
            entry.in_register = false;
            entry.spill_slot = next_spill_slot_++;
        }
    }

    stack_.push_back(entry);
}

GPR RegisterAllocator::popToGPR() {
    if (stack_.empty()) return GPR::X0;

    StackEntry entry = stack_.back();
    stack_.pop_back();

    if (entry.in_register) {
        return entry.gpr;
    }

    // Need to load from spill slot
    GPR r = allocGPR();
    // Caller will emit load instruction
    return r;
}

FPR RegisterAllocator::popToFPR() {
    if (stack_.empty()) return FPR::V0;

    StackEntry entry = stack_.back();
    stack_.pop_back();

    if (entry.in_register) {
        return entry.fpr;
    }

    FPR r = allocFPR();
    return r;
}

bool RegisterAllocator::topIsGPR() const {
    if (stack_.empty()) return false;
    return isIntegerType(stack_.back().type);
}

bool RegisterAllocator::topIsFPR() const {
    if (stack_.empty()) return false;
    return isFloatType(stack_.back().type);
}

GPR RegisterAllocator::allocScratchGPR() {
    return allocGPR();
}

FPR RegisterAllocator::allocScratchFPR() {
    return allocFPR();
}

void RegisterAllocator::freeScratchGPR(GPR r) {
    freeGPR(r);
}

void RegisterAllocator::freeScratchFPR(FPR r) {
    freeFPR(r);
}

GPR RegisterAllocator::allocGPR() {
    if (free_gprs_.empty()) {
        // Spill something
        return GPR::X9;  // Fallback
    }
    GPR r = free_gprs_.back();
    free_gprs_.pop_back();
    return r;
}

FPR RegisterAllocator::allocFPR() {
    if (free_fprs_.empty()) {
        return FPR::V16;  // Fallback
    }
    FPR r = free_fprs_.back();
    free_fprs_.pop_back();
    return r;
}

void RegisterAllocator::freeGPR(GPR r) {
    // Only free scratch registers
    for (auto scratch : RegisterConvention::kScratchGPR) {
        if (scratch == r) {
            free_gprs_.push_back(r);
            return;
        }
    }
}

void RegisterAllocator::freeFPR(FPR r) {
    for (auto scratch : RegisterConvention::kScratchFPR) {
        if (scratch == r) {
            free_fprs_.push_back(r);
            return;
        }
    }
}

void RegisterAllocator::setupLocals(const std::vector<ValType>& locals) {
    locals_.clear();
    size_t gpr_idx = 0;
    size_t fpr_idx = 0;

    for (size_t i = 0; i < locals.size(); ++i) {
        LocalEntry entry;
        entry.type = locals[i];
        entry.spill_slot = static_cast<int32_t>(i);

        if (isIntegerType(locals[i])) {
            if (gpr_idx < RegisterConvention::kLocalGPR.size()) {
                entry.in_register = true;
                entry.gpr = RegisterConvention::kLocalGPR[gpr_idx++];
                saved_gprs_.push_back(entry.gpr);
            } else {
                entry.in_register = false;
            }
        } else {
            if (fpr_idx < RegisterConvention::kLocalFPR.size()) {
                entry.in_register = true;
                entry.fpr = RegisterConvention::kLocalFPR[fpr_idx++];
            } else {
                entry.in_register = false;
            }
        }

        locals_.push_back(entry);
    }

    // Calculate frame size: locals + spill slots
    frame_size_ = (locals.size() + 16) * 8;  // Conservative
    frame_size_ = (frame_size_ + 15) & ~15;  // Align to 16
}

GPR RegisterAllocator::getLocalGPR(uint32_t local_idx) {
    if (local_idx < locals_.size() && locals_[local_idx].in_register) {
        return locals_[local_idx].gpr;
    }
    return GPR::X0;  // Fallback, caller should check
}

FPR RegisterAllocator::getLocalFPR(uint32_t local_idx) {
    if (local_idx < locals_.size() && locals_[local_idx].in_register) {
        return locals_[local_idx].fpr;
    }
    return FPR::V0;
}

int32_t RegisterAllocator::getLocalSpillSlot(uint32_t local_idx) {
    if (local_idx < locals_.size()) {
        return locals_[local_idx].spill_slot;
    }
    return -1;
}

bool RegisterAllocator::localInRegister(uint32_t local_idx) const {
    return local_idx < locals_.size() && locals_[local_idx].in_register;
}

RegisterAllocator::StackState RegisterAllocator::saveState() const {
    return StackState{stack_.size()};
}

void RegisterAllocator::restoreState(const StackState& state) {
    while (stack_.size() > state.height) {
        stack_.pop_back();
    }
}

void RegisterAllocator::spillAll() {
    // Mark all stack entries as spilled
    for (auto& entry : stack_) {
        if (entry.in_register) {
            if (isIntegerType(entry.type)) {
                freeGPR(entry.gpr);
            } else {
                freeFPR(entry.fpr);
            }
            entry.in_register = false;
            entry.spill_slot = next_spill_slot_++;
        }
    }
}

}  // namespace asmwasm::compiler
