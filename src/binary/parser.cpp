#include "binary/parser.hpp"

namespace asmwasm {

Result<Module> Parser::parse(const uint8_t* data, size_t size) {
    Reader reader(data, size);
    Module module;

    TRY(parseHeader(reader));
    TRY(parseSections(reader, module));

    return module;
}

Result<void> Parser::parseHeader(Reader& reader) {
    // Check magic number: \0asm
    auto magic = reader.peekBytes(4);
    if (!magic || magic[0] != 0x00 || magic[1] != 0x61 ||
        magic[2] != 0x73 || magic[3] != 0x6D) {
        return Error(ErrorCode::InvalidMagic, "invalid WASM magic number", 0);
    }
    reader.skip(4);

    // Check version: 1
    auto version = reader.peekBytes(4);
    if (!version || version[0] != 0x01 || version[1] != 0x00 ||
        version[2] != 0x00 || version[3] != 0x00) {
        return Error(ErrorCode::InvalidVersion, "unsupported WASM version", 4);
    }
    reader.skip(4);

    return Result<void>();
}

Result<void> Parser::parseSections(Reader& reader, Module& module) {
    uint8_t last_section_id = 0;

    while (!reader.eof()) {
        size_t section_start = reader.position();

        auto id_result = reader.readByte();
        if (!id_result.ok()) return id_result.error();
        uint8_t section_id = *id_result;

        auto size_result = reader.readVarU32();
        if (!size_result.ok()) return size_result.error();
        uint32_t section_size = *size_result;

        size_t content_start = reader.position();
        size_t content_end = content_start + section_size;

        if (content_end > reader.size()) {
            return Error(ErrorCode::UnexpectedEnd, "section extends past end", section_start);
        }

        // Check section ordering (custom sections can appear anywhere)
        if (section_id != 0 && section_id <= last_section_id) {
            return Error(ErrorCode::InvalidSectionOrder, "sections out of order", section_start);
        }
        if (section_id != 0) {
            last_section_id = section_id;
        }

        switch (static_cast<SectionId>(section_id)) {
            case SectionId::Custom:
                // Skip custom sections
                reader.seek(content_end);
                break;
            case SectionId::Type:
                TRY(parseTypeSection(reader, module));
                break;
            case SectionId::Import:
                TRY(parseImportSection(reader, module));
                break;
            case SectionId::Function:
                TRY(parseFunctionSection(reader, module));
                break;
            case SectionId::Table:
                TRY(parseTableSection(reader, module));
                break;
            case SectionId::Memory:
                TRY(parseMemorySection(reader, module));
                break;
            case SectionId::Global:
                TRY(parseGlobalSection(reader, module));
                break;
            case SectionId::Export:
                TRY(parseExportSection(reader, module));
                break;
            case SectionId::Start:
                TRY(parseStartSection(reader, module));
                break;
            case SectionId::Element:
                TRY(parseElementSection(reader, module));
                break;
            case SectionId::Code:
                TRY(parseCodeSection(reader, module));
                break;
            case SectionId::Data:
                TRY(parseDataSection(reader, module));
                break;
            case SectionId::DataCount:
                // Skip data count section (used for streaming validation)
                reader.seek(content_end);
                break;
            default:
                // Unknown section - skip
                reader.seek(content_end);
                break;
        }

        // Ensure we consumed exactly section_size bytes
        if (reader.position() != content_end) {
            reader.seek(content_end);
        }
    }

    return Result<void>();
}

Result<ValType> Parser::parseValType(Reader& reader) {
    auto byte_result = reader.readByte();
    if (!byte_result.ok()) return byte_result.error();
    uint8_t byte = *byte_result;

    switch (byte) {
        case 0x7F: return ValType::I32;
        case 0x7E: return ValType::I64;
        case 0x7D: return ValType::F32;
        case 0x7C: return ValType::F64;
        default:
            return Error(ErrorCode::InvalidType, "invalid value type", reader.position() - 1);
    }
}

Result<FuncType> Parser::parseFuncType(Reader& reader) {
    auto tag_result = reader.readByte();
    if (!tag_result.ok()) return tag_result.error();
    if (*tag_result != 0x60) {
        return Error(ErrorCode::InvalidType, "expected function type tag 0x60", reader.position() - 1);
    }

    FuncType func_type;

    // Parse parameter types
    auto param_count_result = reader.readVarU32();
    if (!param_count_result.ok()) return param_count_result.error();
    uint32_t param_count = *param_count_result;

    func_type.params.reserve(param_count);
    for (uint32_t i = 0; i < param_count; ++i) {
        auto type_result = parseValType(reader);
        if (!type_result.ok()) return type_result.error();
        func_type.params.push_back(*type_result);
    }

    // Parse result types
    auto result_count_result = reader.readVarU32();
    if (!result_count_result.ok()) return result_count_result.error();
    uint32_t result_count = *result_count_result;

    func_type.results.reserve(result_count);
    for (uint32_t i = 0; i < result_count; ++i) {
        auto type_result = parseValType(reader);
        if (!type_result.ok()) return type_result.error();
        func_type.results.push_back(*type_result);
    }

    return func_type;
}

Result<Limits> Parser::parseLimits(Reader& reader) {
    auto flags_result = reader.readByte();
    if (!flags_result.ok()) return flags_result.error();
    uint8_t flags = *flags_result;

    Limits limits;

    auto min_result = reader.readVarU32();
    if (!min_result.ok()) return min_result.error();
    limits.min = *min_result;

    if (flags & 0x01) {
        auto max_result = reader.readVarU32();
        if (!max_result.ok()) return max_result.error();
        limits.max = *max_result;
    }

    return limits;
}

Result<GlobalType> Parser::parseGlobalType(Reader& reader) {
    auto type_result = parseValType(reader);
    if (!type_result.ok()) return type_result.error();

    auto mut_result = reader.readByte();
    if (!mut_result.ok()) return mut_result.error();

    GlobalType global_type;
    global_type.type = *type_result;
    global_type.mutable_ = (*mut_result == 0x01);

    return global_type;
}

Result<TableType> Parser::parseTableType(Reader& reader) {
    auto elem_type_result = reader.readByte();
    if (!elem_type_result.ok()) return elem_type_result.error();
    if (*elem_type_result != ELEM_TYPE_FUNCREF) {
        return Error(ErrorCode::InvalidType, "unsupported element type", reader.position() - 1);
    }

    auto limits_result = parseLimits(reader);
    if (!limits_result.ok()) return limits_result.error();

    TableType table_type;
    table_type.elem_type = *elem_type_result;
    table_type.limits = *limits_result;

    return table_type;
}

Result<void> Parser::parseTypeSection(Reader& reader, Module& module) {
    auto count_result = reader.readVarU32();
    if (!count_result.ok()) return count_result.error();
    uint32_t count = *count_result;

    module.types.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        auto type_result = parseFuncType(reader);
        if (!type_result.ok()) return type_result.error();
        module.types.push_back(std::move(*type_result));
    }

    return Result<void>();
}

Result<void> Parser::parseImportSection(Reader& reader, Module& module) {
    auto count_result = reader.readVarU32();
    if (!count_result.ok()) return count_result.error();
    uint32_t count = *count_result;

    module.imports.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        Import import;

        auto module_name_result = reader.readName();
        if (!module_name_result.ok()) return module_name_result.error();
        import.module_name = std::move(*module_name_result);

        auto field_name_result = reader.readName();
        if (!field_name_result.ok()) return field_name_result.error();
        import.field_name = std::move(*field_name_result);

        auto kind_result = reader.readByte();
        if (!kind_result.ok()) return kind_result.error();
        import.kind = static_cast<ExternalKind>(*kind_result);

        switch (import.kind) {
            case ExternalKind::Function: {
                auto idx_result = reader.readVarU32();
                if (!idx_result.ok()) return idx_result.error();
                import.index = *idx_result;
                break;
            }
            case ExternalKind::Table: {
                auto table_result = parseTableType(reader);
                if (!table_result.ok()) return table_result.error();
                // Store table in imports (index not used for tables)
                break;
            }
            case ExternalKind::Memory: {
                auto limits_result = parseLimits(reader);
                if (!limits_result.ok()) return limits_result.error();
                break;
            }
            case ExternalKind::Global: {
                auto global_result = parseGlobalType(reader);
                if (!global_result.ok()) return global_result.error();
                break;
            }
        }

        module.imports.push_back(std::move(import));
    }

    return Result<void>();
}

Result<void> Parser::parseFunctionSection(Reader& reader, Module& module) {
    auto count_result = reader.readVarU32();
    if (!count_result.ok()) return count_result.error();
    uint32_t count = *count_result;

    module.func_type_indices.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        auto idx_result = reader.readVarU32();
        if (!idx_result.ok()) return idx_result.error();
        module.func_type_indices.push_back(*idx_result);
    }

    return Result<void>();
}

Result<void> Parser::parseTableSection(Reader& reader, Module& module) {
    auto count_result = reader.readVarU32();
    if (!count_result.ok()) return count_result.error();
    uint32_t count = *count_result;

    module.tables.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        auto table_result = parseTableType(reader);
        if (!table_result.ok()) return table_result.error();
        module.tables.push_back(*table_result);
    }

    return Result<void>();
}

Result<void> Parser::parseMemorySection(Reader& reader, Module& module) {
    auto count_result = reader.readVarU32();
    if (!count_result.ok()) return count_result.error();
    uint32_t count = *count_result;

    module.memories.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        auto limits_result = parseLimits(reader);
        if (!limits_result.ok()) return limits_result.error();
        MemoryType mem;
        mem.limits = *limits_result;
        module.memories.push_back(mem);
    }

    return Result<void>();
}

Result<void> Parser::parseGlobalSection(Reader& reader, Module& module) {
    auto count_result = reader.readVarU32();
    if (!count_result.ok()) return count_result.error();
    uint32_t count = *count_result;

    module.globals.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        GlobalDef global;

        auto type_result = parseGlobalType(reader);
        if (!type_result.ok()) return type_result.error();
        global.type = *type_result;

        auto init_result = parseExpression(reader);
        if (!init_result.ok()) return init_result.error();
        global.init = std::move(*init_result);

        module.globals.push_back(std::move(global));
    }

    return Result<void>();
}

Result<void> Parser::parseExportSection(Reader& reader, Module& module) {
    auto count_result = reader.readVarU32();
    if (!count_result.ok()) return count_result.error();
    uint32_t count = *count_result;

    module.exports.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        Export exp;

        auto name_result = reader.readName();
        if (!name_result.ok()) return name_result.error();
        exp.name = std::move(*name_result);

        auto kind_result = reader.readByte();
        if (!kind_result.ok()) return kind_result.error();
        exp.kind = static_cast<ExternalKind>(*kind_result);

        auto idx_result = reader.readVarU32();
        if (!idx_result.ok()) return idx_result.error();
        exp.index = *idx_result;

        module.exports.push_back(std::move(exp));
    }

    return Result<void>();
}

Result<void> Parser::parseStartSection(Reader& reader, Module& module) {
    auto idx_result = reader.readVarU32();
    if (!idx_result.ok()) return idx_result.error();
    module.start_func = *idx_result;

    return Result<void>();
}

Result<void> Parser::parseElementSection(Reader& reader, Module& module) {
    auto count_result = reader.readVarU32();
    if (!count_result.ok()) return count_result.error();
    uint32_t count = *count_result;

    module.elements.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        ElementSegment elem;

        auto table_idx_result = reader.readVarU32();
        if (!table_idx_result.ok()) return table_idx_result.error();
        elem.table_idx = *table_idx_result;

        auto offset_result = parseExpression(reader);
        if (!offset_result.ok()) return offset_result.error();
        elem.offset = std::move(*offset_result);

        auto func_count_result = reader.readVarU32();
        if (!func_count_result.ok()) return func_count_result.error();
        uint32_t func_count = *func_count_result;

        elem.func_indices.reserve(func_count);
        for (uint32_t j = 0; j < func_count; ++j) {
            auto func_idx_result = reader.readVarU32();
            if (!func_idx_result.ok()) return func_idx_result.error();
            elem.func_indices.push_back(*func_idx_result);
        }

        module.elements.push_back(std::move(elem));
    }

    return Result<void>();
}

Result<void> Parser::parseCodeSection(Reader& reader, Module& module) {
    auto count_result = reader.readVarU32();
    if (!count_result.ok()) return count_result.error();
    uint32_t count = *count_result;

    module.codes.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        auto code_result = parseFuncCode(reader);
        if (!code_result.ok()) return code_result.error();
        module.codes.push_back(std::move(*code_result));
    }

    return Result<void>();
}

Result<FuncCode> Parser::parseFuncCode(Reader& reader) {
    auto size_result = reader.readVarU32();
    if (!size_result.ok()) return size_result.error();
    // size_t code_end = reader.position() + *size_result;

    FuncCode code;

    // Parse locals
    auto local_count_result = reader.readVarU32();
    if (!local_count_result.ok()) return local_count_result.error();
    uint32_t local_count = *local_count_result;

    code.locals.reserve(local_count);
    for (uint32_t i = 0; i < local_count; ++i) {
        LocalDecl local;

        auto count_result = reader.readVarU32();
        if (!count_result.ok()) return count_result.error();
        local.count = *count_result;

        auto type_result = parseValType(reader);
        if (!type_result.ok()) return type_result.error();
        local.type = *type_result;

        code.locals.push_back(local);
    }

    // Parse body expression
    auto body_result = parseExpression(reader);
    if (!body_result.ok()) return body_result.error();
    code.body = std::move(*body_result);

    return code;
}

Result<void> Parser::parseDataSection(Reader& reader, Module& module) {
    auto count_result = reader.readVarU32();
    if (!count_result.ok()) return count_result.error();
    uint32_t count = *count_result;

    module.data.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        DataSegment data;

        auto mem_idx_result = reader.readVarU32();
        if (!mem_idx_result.ok()) return mem_idx_result.error();
        data.memory_idx = *mem_idx_result;

        auto offset_result = parseExpression(reader);
        if (!offset_result.ok()) return offset_result.error();
        data.offset = std::move(*offset_result);

        auto size_result = reader.readVarU32();
        if (!size_result.ok()) return size_result.error();
        uint32_t size = *size_result;

        auto bytes_result = reader.readBytes(size);
        if (!bytes_result.ok()) return bytes_result.error();
        data.data = std::move(*bytes_result);

        module.data.push_back(std::move(data));
    }

    return Result<void>();
}

Result<MemArg> Parser::parseMemArg(Reader& reader) {
    MemArg memarg;

    auto align_result = reader.readVarU32();
    if (!align_result.ok()) return align_result.error();
    memarg.align = *align_result;

    auto offset_result = reader.readVarU32();
    if (!offset_result.ok()) return offset_result.error();
    memarg.offset = *offset_result;

    return memarg;
}

Result<Expression> Parser::parseExpression(Reader& reader) {
    Expression expr;
    int depth = 1;  // Track block nesting

    while (depth > 0) {
        auto instr_result = parseInstruction(reader);
        if (!instr_result.ok()) return instr_result.error();

        Opcode op = instr_result->opcode;

        // Track block depth
        if (op == Opcode::Block || op == Opcode::Loop || op == Opcode::If) {
            depth++;
        } else if (op == Opcode::End) {
            depth--;
        }

        expr.push_back(std::move(*instr_result));
    }

    return expr;
}

Result<Instruction> Parser::parseInstruction(Reader& reader) {
    auto opcode_result = reader.readByte();
    if (!opcode_result.ok()) return opcode_result.error();
    Opcode opcode = static_cast<Opcode>(*opcode_result);

    Instruction instr(opcode);

    // Parse immediate based on opcode
    switch (opcodeImmediate(opcode)) {
        case ImmediateType::None:
            break;

        case ImmediateType::BlockType: {
            auto type_result = reader.readVarI32();
            if (!type_result.ok()) return type_result.error();
            instr.immediate = *type_result;
            break;
        }

        case ImmediateType::LabelIdx:
        case ImmediateType::FuncIdx:
        case ImmediateType::LocalIdx:
        case ImmediateType::GlobalIdx: {
            auto idx_result = reader.readVarU32();
            if (!idx_result.ok()) return idx_result.error();
            instr.immediate = *idx_result;
            break;
        }

        case ImmediateType::TypeIdx: {
            // call_indirect: type index + table index (always 0)
            auto type_result = reader.readVarU32();
            if (!type_result.ok()) return type_result.error();
            auto table_result = reader.readByte();  // Reserved byte (0x00)
            if (!table_result.ok()) return table_result.error();
            instr.immediate = *type_result;
            break;
        }

        case ImmediateType::BrTable: {
            auto count_result = reader.readVarU32();
            if (!count_result.ok()) return count_result.error();
            uint32_t count = *count_result;

            BrTableImm br_table;
            br_table.labels.reserve(count);
            for (uint32_t i = 0; i < count; ++i) {
                auto label_result = reader.readVarU32();
                if (!label_result.ok()) return label_result.error();
                br_table.labels.push_back(*label_result);
            }

            auto default_result = reader.readVarU32();
            if (!default_result.ok()) return default_result.error();
            br_table.default_label = *default_result;

            instr.immediate = std::move(br_table);
            break;
        }

        case ImmediateType::MemArg: {
            auto memarg_result = parseMemArg(reader);
            if (!memarg_result.ok()) return memarg_result.error();
            instr.immediate = *memarg_result;
            break;
        }

        case ImmediateType::MemoryIdx: {
            auto idx_result = reader.readByte();  // Always 0x00
            if (!idx_result.ok()) return idx_result.error();
            break;
        }

        case ImmediateType::I32: {
            auto val_result = reader.readVarI32();
            if (!val_result.ok()) return val_result.error();
            instr.immediate = *val_result;
            break;
        }

        case ImmediateType::I64: {
            auto val_result = reader.readVarI64();
            if (!val_result.ok()) return val_result.error();
            instr.immediate = *val_result;
            break;
        }

        case ImmediateType::F32: {
            auto val_result = reader.readF32();
            if (!val_result.ok()) return val_result.error();
            instr.immediate = *val_result;
            break;
        }

        case ImmediateType::F64: {
            auto val_result = reader.readF64();
            if (!val_result.ok()) return val_result.error();
            instr.immediate = *val_result;
            break;
        }
    }

    return instr;
}

}  // namespace asmwasm
