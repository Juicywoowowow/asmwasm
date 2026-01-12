#pragma once

#include "binary/module.hpp"
#include "binary/reader.hpp"
#include "common/result.hpp"
#include <cstdint>

namespace asmwasm {

class Parser {
public:
    Result<Module> parse(const uint8_t* data, size_t size);

private:
    Result<void> parseHeader(Reader& reader);
    Result<void> parseSections(Reader& reader, Module& module);

    // Section parsers
    Result<void> parseTypeSection(Reader& reader, Module& module);
    Result<void> parseImportSection(Reader& reader, Module& module);
    Result<void> parseFunctionSection(Reader& reader, Module& module);
    Result<void> parseTableSection(Reader& reader, Module& module);
    Result<void> parseMemorySection(Reader& reader, Module& module);
    Result<void> parseGlobalSection(Reader& reader, Module& module);
    Result<void> parseExportSection(Reader& reader, Module& module);
    Result<void> parseStartSection(Reader& reader, Module& module);
    Result<void> parseElementSection(Reader& reader, Module& module);
    Result<void> parseCodeSection(Reader& reader, Module& module);
    Result<void> parseDataSection(Reader& reader, Module& module);

    // Type parsers
    Result<ValType> parseValType(Reader& reader);
    Result<FuncType> parseFuncType(Reader& reader);
    Result<Limits> parseLimits(Reader& reader);
    Result<GlobalType> parseGlobalType(Reader& reader);
    Result<TableType> parseTableType(Reader& reader);

    // Expression parser
    Result<Expression> parseExpression(Reader& reader);
    Result<Instruction> parseInstruction(Reader& reader);
    Result<MemArg> parseMemArg(Reader& reader);

    // Code section helpers
    Result<FuncCode> parseFuncCode(Reader& reader);
};

}  // namespace asmwasm
