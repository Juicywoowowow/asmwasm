#include "compiler/stack_lowering.hpp"

namespace asmwasm::compiler {

using namespace arm64;

StackManager::StackManager(Emitter& emitter)
    : emitter_(emitter) {
    // Initialize free registers
    for (auto r : RegisterConvention::kScratchGPR) {
        free_gprs_.push_back(r);
    }
    for (auto r : RegisterConvention::kScratchFPR) {
        free_fprs_.push_back(r);
    }
}

GPR StackManager::allocGPR() {
    if (free_gprs_.empty()) {
        // Need to spill
        spillAll();
    }
    if (free_gprs_.empty()) {
        return GPR::X9;  // Emergency fallback
    }
    GPR r = free_gprs_.back();
    free_gprs_.pop_back();
    return r;
}

FPR StackManager::allocFPR() {
    if (free_fprs_.empty()) {
        spillAll();
    }
    if (free_fprs_.empty()) {
        return FPR::V16;
    }
    FPR r = free_fprs_.back();
    free_fprs_.pop_back();
    return r;
}

void StackManager::pushGPR(GPR reg, ValType type) {
    StackValue val;
    val.type = type;
    val.in_register = true;
    val.gpr = reg;
    stack_.push_back(val);
}

void StackManager::pushFPR(FPR reg, ValType type) {
    StackValue val;
    val.type = type;
    val.in_register = true;
    val.fpr = reg;
    stack_.push_back(val);
}

void StackManager::pushConstI32(int32_t val) {
    GPR r = allocGPR();
    emitter_.loadImm32(r, static_cast<uint32_t>(val));
    pushGPR(r, ValType::I32);
}

void StackManager::pushConstI64(int64_t val) {
    GPR r = allocGPR();
    emitter_.loadImm64(r, static_cast<uint64_t>(val));
    pushGPR(r, ValType::I64);
}

void StackManager::pushConstF32(float val) {
    // Load via GPR then move to FPR
    GPR tmp = allocGPR();
    uint32_t bits;
    std::memcpy(&bits, &val, sizeof(float));
    emitter_.loadImm32(tmp, bits);

    FPR fr = allocFPR();
    emitter_.emit(Encoder::fmovFromGP(fr, tmp, false));
    free_gprs_.push_back(tmp);

    pushFPR(fr, ValType::F32);
}

void StackManager::pushConstF64(double val) {
    GPR tmp = allocGPR();
    uint64_t bits;
    std::memcpy(&bits, &val, sizeof(double));
    emitter_.loadImm64(tmp, bits);

    FPR fr = allocFPR();
    emitter_.emit(Encoder::fmovFromGP(fr, tmp, true));
    free_gprs_.push_back(tmp);

    pushFPR(fr, ValType::F64);
}

GPR StackManager::popToGPR() {
    if (stack_.empty()) return GPR::X0;

    StackValue val = stack_.back();
    stack_.pop_back();

    if (val.in_register) {
        return val.gpr;
    }

    // Load from spill slot
    GPR r = allocGPR();
    bool is64 = val.type == ValType::I64;
    emitter_.emit(Encoder::ldrOffset(r, GPR::X29, val.spill_offset, is64));
    return r;
}

FPR StackManager::popToFPR() {
    if (stack_.empty()) return FPR::V0;

    StackValue val = stack_.back();
    stack_.pop_back();

    if (val.in_register) {
        return val.fpr;
    }

    FPR r = allocFPR();
    bool is64 = val.type == ValType::F64;
    emitter_.emit(Encoder::fldrOffset(r, GPR::X29, val.spill_offset, is64));
    return r;
}

void StackManager::drop() {
    if (stack_.empty()) return;

    StackValue val = stack_.back();
    stack_.pop_back();

    if (val.in_register) {
        if (isIntegerType(val.type)) {
            free_gprs_.push_back(val.gpr);
        } else {
            free_fprs_.push_back(val.fpr);
        }
    }
}

ValType StackManager::peekType() const {
    if (stack_.empty()) return ValType::I32;
    return stack_.back().type;
}

void StackManager::truncate(size_t height) {
    while (stack_.size() > height) {
        drop();
    }
}

void StackManager::spillAll() {
    for (auto& val : stack_) {
        if (val.in_register) {
            val.spill_offset = next_spill_offset_;
            next_spill_offset_ += 8;

            if (isIntegerType(val.type)) {
                emitter_.emit(Encoder::strOffset(val.gpr, GPR::X29, val.spill_offset, true));
                free_gprs_.push_back(val.gpr);
            } else {
                emitter_.emit(Encoder::fstrOffset(val.fpr, GPR::X29, val.spill_offset,
                                                  val.type == ValType::F64));
                free_fprs_.push_back(val.fpr);
            }

            val.in_register = false;
        }
    }
}

GPR StackManager::getScratchGPR() {
    return allocGPR();
}

FPR StackManager::getScratchFPR() {
    return allocFPR();
}

void StackManager::releaseScratch(GPR r) {
    free_gprs_.push_back(r);
}

void StackManager::releaseScratch(FPR r) {
    free_fprs_.push_back(r);
}

}  // namespace asmwasm::compiler
