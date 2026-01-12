#pragma once

#include <cstdint>
#include <cstddef>
#include <vector>

namespace asmwasm::arm64 {

// Relocation types
enum class RelocType {
    Branch,          // B/BL instruction
    CondBranch,      // B.cond instruction
    BranchTable,     // Entry in jump table
};

// Relocation entry
struct Relocation {
    RelocType type;
    size_t offset;       // Instruction offset in code buffer
    size_t target;       // Target offset (when resolved)
    uint32_t label_idx;  // For unresolved references

    bool resolved = false;
};

// Label for branch targets
struct Label {
    size_t offset = 0;
    bool bound = false;
};

// Manages relocations and labels during code generation
class RelocationManager {
public:
    // Create a new label
    uint32_t createLabel();

    // Bind label to current position
    void bindLabel(uint32_t label_idx, size_t offset);

    // Record a branch that needs relocation
    void addBranch(size_t offset, uint32_t label_idx);

    // Record a conditional branch
    void addCondBranch(size_t offset, uint32_t label_idx);

    // Resolve all relocations in the code buffer
    void resolve(std::vector<uint32_t>& code);

    // Check if label is bound
    bool isBound(uint32_t label_idx) const;

    // Get label offset (only valid if bound)
    size_t labelOffset(uint32_t label_idx) const;

private:
    std::vector<Label> labels_;
    std::vector<Relocation> relocations_;
};

}  // namespace asmwasm::arm64
