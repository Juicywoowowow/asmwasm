#pragma once

#include "codegen/arm64/emitter.hpp"
#include "codegen/arm64/relocations.hpp"
#include "common/types.hpp"
#include <cstdint>
#include <vector>

namespace asmwasm::compiler {

// Control frame for block/loop/if tracking
struct ControlFrame {
    enum class Kind { Block, Loop, If };

    Kind kind;
    uint32_t label;          // Label for branch targets
    uint32_t else_label;     // For if blocks
    size_t stack_height;     // Stack height at entry
    FuncType type;           // Block type

    // For loops, the label points to the start
    // For blocks/if, the label points to the end
};

class ControlFlowManager {
public:
    ControlFlowManager(arm64::Emitter& emitter, arm64::RelocationManager& relocs);

    // Enter control structures
    void enterBlock(const FuncType& type, size_t stack_height);
    void enterLoop(const FuncType& type, size_t stack_height);
    void enterIf(const FuncType& type, size_t stack_height, arm64::GPR condition);
    void enterElse();

    // Exit control structure (on 'end')
    void exitBlock();

    // Branch instructions
    void emitBr(uint32_t depth);
    void emitBrIf(uint32_t depth, arm64::GPR condition);
    void emitBrTable(const std::vector<uint32_t>& labels, uint32_t default_label,
                     arm64::GPR index);

    // Get current control depth
    size_t depth() const { return frames_.size(); }

    // Check if current frame is an If block with results
    bool currentIsIfWithResult() const;

    // Get the stack height at current frame entry
    size_t currentStackHeight() const;

    // Get stack height for a label
    size_t getLabelStackHeight(uint32_t depth) const;

    // Get result types for a label
    const std::vector<ValType>& getLabelResultTypes(uint32_t depth) const;

    // Get current frame's result types
    const std::vector<ValType>& currentResultTypes() const;

    // Check if current frame is an If block (for End handling)
    bool currentIsIf() const;

private:
    arm64::Emitter& emitter_;
    arm64::RelocationManager& relocs_;
    std::vector<ControlFrame> frames_;

    ControlFrame& getFrame(uint32_t depth);
};

}  // namespace asmwasm::compiler
