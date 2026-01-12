#include "codegen/arm64/emitter.hpp"
#include <cstring>

namespace asmwasm::arm64 {

void Emitter::emit(uint32_t instr) {
    code_.push_back(instr);
}

void Emitter::copyTo(void* dest) const {
    std::memcpy(dest, code_.data(), size());
}

size_t Emitter::emitPlaceholder() {
    size_t offset = code_.size();
    code_.push_back(Encoder::nop());
    return offset;
}

void Emitter::patch(size_t offset, uint32_t instr) {
    code_[offset] = instr;
}

void Emitter::patchBranch(size_t branch_offset, size_t target_offset) {
    int32_t delta = static_cast<int32_t>(target_offset - branch_offset) * 4;
    code_[branch_offset] = Encoder::b(delta);
}

void Emitter::loadImm64(GPR rd, uint64_t imm) {
    if (imm == 0) {
        emit(Encoder::movz(rd, 0, 0, true));
        return;
    }

    // Check for simple patterns
    uint16_t parts[4] = {
        static_cast<uint16_t>(imm),
        static_cast<uint16_t>(imm >> 16),
        static_cast<uint16_t>(imm >> 32),
        static_cast<uint16_t>(imm >> 48)
    };

    // Count non-zero parts
    int non_zero = 0;
    int first_non_zero = -1;
    for (int i = 0; i < 4; ++i) {
        if (parts[i] != 0) {
            non_zero++;
            if (first_non_zero < 0) first_non_zero = i;
        }
    }

    // Check for all-ones patterns (use MOVN)
    int zero_parts = 0;
    int first_zero = -1;
    for (int i = 0; i < 4; ++i) {
        if (parts[i] == 0xFFFF) {
            zero_parts++;
        } else if (first_zero < 0) {
            first_zero = i;
        }
    }

    if (zero_parts >= 3 && first_zero >= 0) {
        // Use MOVN
        emit(Encoder::movn(rd, ~parts[first_zero], first_zero * 16, true));
        return;
    }

    // Use MOVZ for first part, MOVK for rest
    bool first = true;
    for (int i = 0; i < 4; ++i) {
        if (parts[i] != 0 || (first && i == first_non_zero)) {
            if (first) {
                emit(Encoder::movz(rd, parts[i], i * 16, true));
                first = false;
            } else {
                emit(Encoder::movk(rd, parts[i], i * 16, true));
            }
        }
    }

    if (first) {
        // imm was 0 but we handled that above
        emit(Encoder::movz(rd, 0, 0, true));
    }
}

void Emitter::loadImm32(GPR rd, uint32_t imm) {
    if (imm == 0) {
        emit(Encoder::movz(rd, 0, 0, false));
        return;
    }

    uint16_t lo = static_cast<uint16_t>(imm);
    uint16_t hi = static_cast<uint16_t>(imm >> 16);

    if (hi == 0) {
        emit(Encoder::movz(rd, lo, 0, false));
    } else if (lo == 0) {
        emit(Encoder::movz(rd, hi, 16, false));
    } else if (hi == 0xFFFF) {
        emit(Encoder::movn(rd, ~lo, 0, false));
    } else if (lo == 0xFFFF) {
        emit(Encoder::movn(rd, ~hi, 16, false));
    } else {
        emit(Encoder::movz(rd, lo, 0, false));
        emit(Encoder::movk(rd, hi, 16, false));
    }
}

void Emitter::emitPrologue(size_t frame_size, const std::vector<GPR>& saved_gprs) {
    // Align frame size to 16 bytes
    frame_size = (frame_size + 15) & ~15;

    // STP x29, x30, [sp, #-frame_size]!
    emit(Encoder::stpPre(GPR::X29, GPR::X30, GPR::XZR, -static_cast<int32_t>(frame_size)));

    // MOV x29, sp
    emit(Encoder::addImm(GPR::X29, GPR::XZR, 0, true));  // ADD x29, sp, #0

    // Save callee-saved registers
    int32_t offset = 16;  // After FP and LR
    for (size_t i = 0; i < saved_gprs.size(); i += 2) {
        if (i + 1 < saved_gprs.size()) {
            // Save pair
            emit(Encoder::strOffset(saved_gprs[i], GPR::X29, offset, true));
            emit(Encoder::strOffset(saved_gprs[i + 1], GPR::X29, offset + 8, true));
            offset += 16;
        } else {
            // Save single
            emit(Encoder::strOffset(saved_gprs[i], GPR::X29, offset, true));
            offset += 8;
        }
    }
}

void Emitter::emitEpilogue(size_t frame_size, const std::vector<GPR>& saved_gprs) {
    frame_size = (frame_size + 15) & ~15;

    // Restore callee-saved registers
    int32_t offset = 16;
    for (size_t i = 0; i < saved_gprs.size(); i += 2) {
        if (i + 1 < saved_gprs.size()) {
            emit(Encoder::ldrOffset(saved_gprs[i], GPR::X29, offset, true));
            emit(Encoder::ldrOffset(saved_gprs[i + 1], GPR::X29, offset + 8, true));
            offset += 16;
        } else {
            emit(Encoder::ldrOffset(saved_gprs[i], GPR::X29, offset, true));
            offset += 8;
        }
    }

    // LDP x29, x30, [sp], #frame_size
    emit(Encoder::ldpPost(GPR::X29, GPR::X30, GPR::XZR, static_cast<int32_t>(frame_size)));

    // RET
    emit(Encoder::ret());
}

}  // namespace asmwasm::arm64
