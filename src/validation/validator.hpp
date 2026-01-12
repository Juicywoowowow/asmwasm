#pragma once

#include "binary/module.hpp"
#include "common/result.hpp"

namespace asmwasm {

class Validator {
public:
    Result<void> validate(const Module& module);

private:
    Result<void> validateTypes(const Module& module);
    Result<void> validateImports(const Module& module);
    Result<void> validateFunctions(const Module& module);
    Result<void> validateTables(const Module& module);
    Result<void> validateMemories(const Module& module);
    Result<void> validateGlobals(const Module& module);
    Result<void> validateExports(const Module& module);
    Result<void> validateStart(const Module& module);
    Result<void> validateElements(const Module& module);
    Result<void> validateCode(const Module& module);
    Result<void> validateData(const Module& module);
};

}  // namespace asmwasm
