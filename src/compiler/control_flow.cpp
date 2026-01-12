#include "compiler/control_flow.hpp"

namespace asmwasm::compiler {

using namespace arm64;

ControlFlowManager::ControlFlowManager(Emitter& emitter, RelocationManager& relocs)
    : emitter_(emitter), relocs_(relocs) {}

void ControlFlowManager::enterBlock(const FuncType& type, size_t stack_height) {
    ControlFrame frame;
    frame.kind = ControlFrame::Kind::Block;
    frame.label = relocs_.createLabel();
    frame.else_label = 0;
    frame.stack_height = stack_height;
    frame.type = type;
    frames_.push_back(frame);
}

void ControlFlowManager::enterLoop(const FuncType& type, size_t stack_height) {
    ControlFrame frame;
    frame.kind = ControlFrame::Kind::Loop;
    frame.label = relocs_.createLabel();
    frame.else_label = 0;
    frame.stack_height = stack_height;
    frame.type = type;

    // Bind loop label to current position (loops branch backward)
    relocs_.bindLabel(frame.label, emitter_.offset());

    frames_.push_back(frame);
}

void ControlFlowManager::enterIf(const FuncType& type, size_t stack_height, GPR condition) {
    ControlFrame frame;
    frame.kind = ControlFrame::Kind::If;
    frame.label = relocs_.createLabel();      // End label
    frame.else_label = relocs_.createLabel(); // Else label
    frame.stack_height = stack_height;
    frame.type = type;

    // Emit CBZ to branch to else if condition is false
    size_t br_offset = emitter_.offset();
    emitter_.emit(Encoder::cbz(condition, 0, true));  // Placeholder
    relocs_.addCondBranch(br_offset, frame.else_label);

    frames_.push_back(frame);
}

void ControlFlowManager::enterElse() {
    if (frames_.empty()) return;

    ControlFrame& frame = frames_.back();
    if (frame.kind != ControlFrame::Kind::If) return;

    // Branch over else block
    size_t br_offset = emitter_.emitPlaceholder();
    relocs_.addBranch(br_offset, frame.label);

    // Bind else label
    relocs_.bindLabel(frame.else_label, emitter_.offset());
}

void ControlFlowManager::exitBlock() {
    if (frames_.empty()) return;

    ControlFrame frame = frames_.back();
    frames_.pop_back();

    // Bind end label (for blocks and if)
    if (frame.kind != ControlFrame::Kind::Loop) {
        relocs_.bindLabel(frame.label, emitter_.offset());
    }

    // For if without else, bind else label to end
    if (frame.kind == ControlFrame::Kind::If) {
        if (!relocs_.isBound(frame.else_label)) {
            relocs_.bindLabel(frame.else_label, emitter_.offset());
        }
    }
}

void ControlFlowManager::emitBr(uint32_t depth) {
    ControlFrame& target = getFrame(depth);

    // Emit branch placeholder
    size_t br_offset = emitter_.emitPlaceholder();
    relocs_.addBranch(br_offset, target.label);
}

void ControlFlowManager::emitBrIf(uint32_t depth, GPR condition) {
    ControlFrame& target = getFrame(depth);

    // CBNZ condition, target
    // We emit a placeholder and patch it
    size_t br_offset = emitter_.offset();
    emitter_.emit(Encoder::cbnz(condition, 0, true));  // Placeholder
    relocs_.addCondBranch(br_offset, target.label);
}

void ControlFlowManager::emitBrTable(const std::vector<uint32_t>& labels,
                                      uint32_t default_label, GPR index) {
    // Bounds check
    emitter_.emit(Encoder::cmpImm(index, static_cast<uint32_t>(labels.size()), true));

    // If out of bounds, branch to default
    size_t default_br = emitter_.emitPlaceholder();
    ControlFrame& default_target = getFrame(default_label);
    emitter_.emit(Encoder::bCond(Cond::HS, 0));  // Will be patched
    relocs_.addCondBranch(default_br, default_target.label);

    // For simplicity, emit a sequence of comparisons
    // A real implementation would use a jump table
    for (size_t i = 0; i < labels.size(); ++i) {
        emitter_.emit(Encoder::cmpImm(index, static_cast<uint32_t>(i), true));
        size_t br_offset = emitter_.emitPlaceholder();
        ControlFrame& target = getFrame(labels[i]);
        emitter_.emit(Encoder::bCond(Cond::EQ, 0));
        relocs_.addCondBranch(br_offset, target.label);
    }

    // Default case (shouldn't reach here due to bounds check)
    size_t final_br = emitter_.emitPlaceholder();
    relocs_.addBranch(final_br, default_target.label);
}

ControlFrame& ControlFlowManager::getFrame(uint32_t depth) {
    return frames_[frames_.size() - 1 - depth];
}

size_t ControlFlowManager::getLabelStackHeight(uint32_t depth) const {
    const ControlFrame& frame = frames_[frames_.size() - 1 - depth];
    return frame.stack_height;
}

const std::vector<ValType>& ControlFlowManager::getLabelResultTypes(uint32_t depth) const {
    const ControlFrame& frame = frames_[frames_.size() - 1 - depth];
    if (frame.kind == ControlFrame::Kind::Loop) {
        return frame.type.params;  // Loop branches use params
    }
    return frame.type.results;
}

bool ControlFlowManager::currentIsIfWithResult() const {
    if (frames_.empty()) return false;
    const ControlFrame& frame = frames_.back();
    return frame.kind == ControlFrame::Kind::If && !frame.type.results.empty();
}

size_t ControlFlowManager::currentStackHeight() const {
    if (frames_.empty()) return 0;
    return frames_.back().stack_height;
}

const std::vector<ValType>& ControlFlowManager::currentResultTypes() const {
    static std::vector<ValType> empty;
    if (frames_.empty()) return empty;
    return frames_.back().type.results;
}

bool ControlFlowManager::currentIsIf() const {
    if (frames_.empty()) return false;
    return frames_.back().kind == ControlFrame::Kind::If;
}

}  // namespace asmwasm::compiler
