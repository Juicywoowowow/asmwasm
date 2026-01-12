#include "codegen/arm64/relocations.hpp"
#include "codegen/arm64/encoder.hpp"

namespace asmwasm::arm64 {

uint32_t RelocationManager::createLabel() {
    uint32_t idx = static_cast<uint32_t>(labels_.size());
    labels_.push_back(Label{});
    return idx;
}

void RelocationManager::bindLabel(uint32_t label_idx, size_t offset) {
    if (label_idx < labels_.size()) {
        labels_[label_idx].offset = offset;
        labels_[label_idx].bound = true;
    }
}

void RelocationManager::addBranch(size_t offset, uint32_t label_idx) {
    Relocation rel;
    rel.type = RelocType::Branch;
    rel.offset = offset;
    rel.label_idx = label_idx;
    rel.resolved = false;
    relocations_.push_back(rel);
}

void RelocationManager::addCondBranch(size_t offset, uint32_t label_idx) {
    Relocation rel;
    rel.type = RelocType::CondBranch;
    rel.offset = offset;
    rel.label_idx = label_idx;
    rel.resolved = false;
    relocations_.push_back(rel);
}

void RelocationManager::resolve(std::vector<uint32_t>& code) {
    for (auto& rel : relocations_) {
        if (rel.resolved) continue;
        if (rel.label_idx >= labels_.size()) continue;

        const Label& label = labels_[rel.label_idx];
        if (!label.bound) continue;

        int32_t delta = static_cast<int32_t>(label.offset - rel.offset) * 4;
        int32_t imm19 = delta >> 2;

        switch (rel.type) {
            case RelocType::Branch:
                code[rel.offset] = Encoder::b(delta);
                break;

            case RelocType::CondBranch: {
                // Check if it's CBZ/CBNZ or B.cond
                uint32_t orig = code[rel.offset];
                uint32_t opc_byte = (orig >> 24) & 0xFF;

                if (opc_byte == 0x34 || opc_byte == 0xB4) {
                    // CBZ (0x34 for 32-bit, 0xB4 for 64-bit)
                    uint32_t sf = orig & 0x80000000;
                    uint32_t rt = orig & 0x1F;
                    code[rel.offset] = sf | (0b0110100 << 24) |
                                       ((static_cast<uint32_t>(imm19) & 0x7FFFF) << 5) | rt;
                } else if (opc_byte == 0x35 || opc_byte == 0xB5) {
                    // CBNZ (0x35 for 32-bit, 0xB5 for 64-bit)
                    uint32_t sf = orig & 0x80000000;
                    uint32_t rt = orig & 0x1F;
                    code[rel.offset] = sf | (0b0110101 << 24) |
                                       ((static_cast<uint32_t>(imm19) & 0x7FFFF) << 5) | rt;
                } else {
                    // B.cond - preserve condition code
                    Cond cond = static_cast<Cond>(orig & 0xF);
                    code[rel.offset] = Encoder::bCond(cond, delta);
                }
                break;
            }

            case RelocType::BranchTable:
                // Store relative offset as 32-bit signed
                code[rel.offset] = static_cast<uint32_t>(delta);
                break;
        }

        rel.resolved = true;
    }
}

bool RelocationManager::isBound(uint32_t label_idx) const {
    return label_idx < labels_.size() && labels_[label_idx].bound;
}

size_t RelocationManager::labelOffset(uint32_t label_idx) const {
    if (label_idx < labels_.size() && labels_[label_idx].bound) {
        return labels_[label_idx].offset;
    }
    return 0;
}

}  // namespace asmwasm::arm64
