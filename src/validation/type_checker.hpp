#pragma once

#include "binary/module.hpp"
#include "common/result.hpp"
#include <vector>

namespace asmwasm {

// Control frame for block structure tracking
struct ControlFrame {
    enum class Kind { Block, Loop, If };

    Kind kind;
    FuncType type;           // Block signature
    size_t height;           // Stack height at block entry
    bool unreachable;        // Whether code is unreachable
    bool has_else;           // For if blocks
};

class TypeChecker {
public:
    TypeChecker(const Module& module, uint32_t func_idx);

    Result<void> check();

private:
    const Module& module_;
    uint32_t func_idx_;
    const FuncType* func_type_;
    std::vector<ValType> locals_;

    // Operand stack
    std::vector<ValType> stack_;

    // Control stack
    std::vector<ControlFrame> control_;

    // Stack operations
    Result<void> push(ValType type);
    Result<ValType> pop();
    Result<void> popExpect(ValType expected);
    Result<void> popExpectI32();

    // Control flow
    Result<void> pushControl(ControlFrame::Kind kind, const FuncType& type);
    Result<void> popControl();
    ControlFrame& getLabel(uint32_t depth);

    // Check individual instructions
    Result<void> checkInstruction(const Instruction& instr);
    Result<void> checkBlock(const Instruction& instr);
    Result<void> checkBr(uint32_t depth);
    Result<void> checkBrIf(uint32_t depth);
    Result<void> checkBrTable(const BrTableImm& br_table);
    Result<void> checkCall(uint32_t func_idx);
    Result<void> checkCallIndirect(uint32_t type_idx);

    // Type helpers
    FuncType blockType(int32_t type) const;
    bool isNumericType(ValType type) const;
};

}  // namespace asmwasm
