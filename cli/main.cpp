#include "vm/engine.hpp"
#include "binary/parser.hpp"
#include "compiler/compiler.hpp"
#include "runtime/jit_memory.hpp"
#include "validation/validator.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>

using namespace asmwasm;

void printUsage(const char* program) {
    std::cerr << "Usage: " << program << " [options] <wasm_file> [function] [args...]\n\n"
              << "Options:\n"
              << "  --dump       Dump generated machine code (hex)\n"
              << "  --help       Show this help\n\n"
              << "Arguments:\n"
              << "  wasm_file    Path to .wasm binary file\n"
              << "  function     Exported function name (default: main or _start)\n"
              << "  args         Function arguments (format: type:value)\n"
              << "               Types: i32, i64, f32, f64\n\n"
              << "Examples:\n"
              << "  " << program << " module.wasm\n"
              << "  " << program << " module.wasm add i32:5 i32:3\n"
              << "  " << program << " --dump module.wasm\n";
}

std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        throw std::runtime_error("Cannot open file: " + path);
    }

    auto size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> buffer(static_cast<size_t>(size));
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        throw std::runtime_error("Failed to read file: " + path);
    }

    return buffer;
}

Value parseArg(const std::string& arg) {
    auto colon = arg.find(':');
    if (colon == std::string::npos) {
        throw std::runtime_error("Invalid argument format: " + arg +
                                " (expected type:value, e.g. i32:42)");
    }

    std::string type = arg.substr(0, colon);
    std::string value = arg.substr(colon + 1);

    if (type == "i32") {
        return Value::i32(std::stoi(value));
    } else if (type == "i64") {
        return Value::i64(std::stoll(value));
    } else if (type == "f32") {
        return Value::f32(std::stof(value));
    } else if (type == "f64") {
        return Value::f64(std::stod(value));
    }

    throw std::runtime_error("Unknown type: " + type);
}

void printValue(const Value& val) {
    switch (val.type()) {
        case ValType::I32:
            std::cout << val.asI32();
            break;
        case ValType::I64:
            std::cout << val.asI64();
            break;
        case ValType::F32:
            std::cout << val.asF32();
            break;
        case ValType::F64:
            std::cout << val.asF64();
            break;
    }
    std::cout << "\n";
}

const char* gprName(int r, bool is64) {
    static const char* x_names[] = {
        "x0", "x1", "x2", "x3", "x4", "x5", "x6", "x7",
        "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15",
        "x16", "x17", "x18", "x19", "x20", "x21", "x22", "x23",
        "x24", "x25", "x26", "x27", "x28", "x29", "x30", "sp/xzr"
    };
    static const char* w_names[] = {
        "w0", "w1", "w2", "w3", "w4", "w5", "w6", "w7",
        "w8", "w9", "w10", "w11", "w12", "w13", "w14", "w15",
        "w16", "w17", "w18", "w19", "w20", "w21", "w22", "w23",
        "w24", "w25", "w26", "w27", "w28", "w29", "w30", "wsp/wzr"
    };
    return is64 ? x_names[r & 31] : w_names[r & 31];
}

std::string disassemble(uint32_t instr, uint32_t addr) {
    char buf[128];

    // Extract common fields
    uint32_t rd = instr & 0x1F;
    uint32_t rn = (instr >> 5) & 0x1F;
    uint32_t rm = (instr >> 16) & 0x1F;
    bool sf = (instr >> 31) & 1;  // 64-bit if set

    // STP/LDP (load/store pair)
    if ((instr & 0x7FC00000) == 0x29000000) {  // STP signed offset
        int32_t imm7 = ((instr >> 15) & 0x7F);
        if (imm7 & 0x40) imm7 |= ~0x7F;  // sign extend
        uint32_t rt2 = (instr >> 10) & 0x1F;
        bool is_load = (instr >> 22) & 1;
        snprintf(buf, sizeof(buf), "%s\t%s, %s, [%s, #%d]",
                 is_load ? "ldp" : "stp",
                 gprName(rd, sf), gprName(rt2, sf), gprName(rn, true), imm7 * 8);
        return buf;
    }
    if ((instr & 0x7FC00000) == 0x29800000) {  // STP pre-index
        int32_t imm7 = ((instr >> 15) & 0x7F);
        if (imm7 & 0x40) imm7 |= ~0x7F;
        uint32_t rt2 = (instr >> 10) & 0x1F;
        bool is_load = (instr >> 22) & 1;
        snprintf(buf, sizeof(buf), "%s\t%s, %s, [%s, #%d]!",
                 is_load ? "ldp" : "stp",
                 gprName(rd, sf), gprName(rt2, sf), gprName(rn, true), imm7 * 8);
        return buf;
    }
    if ((instr & 0x7FC00000) == 0x28C00000) {  // LDP post-index
        int32_t imm7 = ((instr >> 15) & 0x7F);
        if (imm7 & 0x40) imm7 |= ~0x7F;
        uint32_t rt2 = (instr >> 10) & 0x1F;
        snprintf(buf, sizeof(buf), "ldp\t%s, %s, [%s], #%d",
                 gprName(rd, sf), gprName(rt2, sf), gprName(rn, true), imm7 * 8);
        return buf;
    }

    // LDR/STR unsigned offset
    if ((instr & 0x3B000000) == 0x39000000) {
        uint32_t imm12 = (instr >> 10) & 0xFFF;
        bool is_load = (instr >> 22) & 1;
        int size = (instr >> 30) & 3;
        int scale = (size == 3) ? 8 : (size == 2) ? 4 : (size == 1) ? 2 : 1;
        snprintf(buf, sizeof(buf), "%s\t%s, [%s, #%d]",
                 is_load ? "ldr" : "str",
                 gprName(rd, size >= 2), gprName(rn, true), imm12 * scale);
        return buf;
    }

    // ADD/SUB immediate
    if ((instr & 0x1F000000) == 0x11000000) {
        bool is_sub = (instr >> 30) & 1;
        uint32_t imm12 = (instr >> 10) & 0xFFF;
        uint32_t shift = ((instr >> 22) & 3) * 12;
        snprintf(buf, sizeof(buf), "%s\t%s, %s, #%d%s",
                 is_sub ? "sub" : "add",
                 gprName(rd, sf), gprName(rn, sf), imm12,
                 shift ? ", lsl #12" : "");
        return buf;
    }

    // ADD/SUB register
    if ((instr & 0x1F200000) == 0x0B000000) {
        bool is_sub = (instr >> 30) & 1;
        snprintf(buf, sizeof(buf), "%s\t%s, %s, %s",
                 is_sub ? "sub" : "add",
                 gprName(rd, sf), gprName(rn, sf), gprName(rm, sf));
        return buf;
    }

    // MOV (ORR with XZR)
    if ((instr & 0x7F800000) == 0x2A000000 && rn == 31) {
        snprintf(buf, sizeof(buf), "mov\t%s, %s", gprName(rd, sf), gprName(rm, sf));
        return buf;
    }

    // ORR/AND/EOR register
    if ((instr & 0x1F000000) == 0x0A000000) {
        uint32_t opc = (instr >> 29) & 3;
        const char* ops[] = {"and", "orr", "eor", "ands"};
        snprintf(buf, sizeof(buf), "%s\t%s, %s, %s",
                 ops[opc], gprName(rd, sf), gprName(rn, sf), gprName(rm, sf));
        return buf;
    }

    // MUL (MADD with XZR)
    if ((instr & 0x7FE08000) == 0x1B000000) {
        uint32_t ra = (instr >> 10) & 0x1F;
        if (ra == 31) {
            snprintf(buf, sizeof(buf), "mul\t%s, %s, %s",
                     gprName(rd, sf), gprName(rn, sf), gprName(rm, sf));
        } else {
            snprintf(buf, sizeof(buf), "madd\t%s, %s, %s, %s",
                     gprName(rd, sf), gprName(rn, sf), gprName(rm, sf), gprName(ra, sf));
        }
        return buf;
    }

    // SDIV/UDIV
    if ((instr & 0x7FE0FC00) == 0x1AC00800) {
        bool is_signed = !((instr >> 10) & 1);
        snprintf(buf, sizeof(buf), "%s\t%s, %s, %s",
                 is_signed ? "sdiv" : "udiv",
                 gprName(rd, sf), gprName(rn, sf), gprName(rm, sf));
        return buf;
    }

    // CMP (SUBS with XZR dest)
    if ((instr & 0x7F20001F) == 0x6B00001F) {
        snprintf(buf, sizeof(buf), "cmp\t%s, %s", gprName(rn, sf), gprName(rm, sf));
        return buf;
    }
    if ((instr & 0x7F80001F) == 0x7100001F) {
        uint32_t imm12 = (instr >> 10) & 0xFFF;
        snprintf(buf, sizeof(buf), "cmp\t%s, #%d", gprName(rn, sf), imm12);
        return buf;
    }

    // CSET (CSINC with XZR)
    if ((instr & 0x7FE00C00) == 0x1A800400) {
        uint32_t cond = ((instr >> 12) & 0xF) ^ 1;
        const char* conds[] = {"eq","ne","cs","cc","mi","pl","vs","vc","hi","ls","ge","lt","gt","le","al","nv"};
        snprintf(buf, sizeof(buf), "cset\t%s, %s", gprName(rd, sf), conds[cond]);
        return buf;
    }

    // B (unconditional)
    if ((instr & 0xFC000000) == 0x14000000) {
        int32_t imm26 = instr & 0x3FFFFFF;
        if (imm26 & 0x2000000) imm26 |= ~0x3FFFFFF;
        snprintf(buf, sizeof(buf), "b\t0x%x", addr + imm26 * 4);
        return buf;
    }

    // BL
    if ((instr & 0xFC000000) == 0x94000000) {
        int32_t imm26 = instr & 0x3FFFFFF;
        if (imm26 & 0x2000000) imm26 |= ~0x3FFFFFF;
        snprintf(buf, sizeof(buf), "bl\t0x%x", addr + imm26 * 4);
        return buf;
    }

    // B.cond
    if ((instr & 0xFF000010) == 0x54000000) {
        int32_t imm19 = (instr >> 5) & 0x7FFFF;
        if (imm19 & 0x40000) imm19 |= ~0x7FFFF;
        uint32_t cond = instr & 0xF;
        const char* conds[] = {"eq","ne","cs","cc","mi","pl","vs","vc","hi","ls","ge","lt","gt","le","al","nv"};
        snprintf(buf, sizeof(buf), "b.%s\t0x%x", conds[cond], addr + imm19 * 4);
        return buf;
    }

    // CBZ/CBNZ
    if ((instr & 0x7E000000) == 0x34000000) {
        int32_t imm19 = (instr >> 5) & 0x7FFFF;
        if (imm19 & 0x40000) imm19 |= ~0x7FFFF;
        bool is_nz = (instr >> 24) & 1;
        snprintf(buf, sizeof(buf), "%s\t%s, 0x%x",
                 is_nz ? "cbnz" : "cbz", gprName(rd, sf), addr + imm19 * 4);
        return buf;
    }

    // BLR
    if ((instr & 0xFFFFFC1F) == 0xD63F0000) {
        snprintf(buf, sizeof(buf), "blr\t%s", gprName(rn, true));
        return buf;
    }

    // BR
    if ((instr & 0xFFFFFC1F) == 0xD61F0000) {
        snprintf(buf, sizeof(buf), "br\t%s", gprName(rn, true));
        return buf;
    }

    // RET
    if ((instr & 0xFFFFFC1F) == 0xD65F0000) {
        if (rn == 30) {
            return "ret";
        }
        snprintf(buf, sizeof(buf), "ret\t%s", gprName(rn, true));
        return buf;
    }

    // MOVZ/MOVK/MOVN
    if ((instr & 0x1F800000) == 0x12800000) {
        uint32_t opc = (instr >> 29) & 3;
        uint32_t hw = (instr >> 21) & 3;
        uint32_t imm16 = (instr >> 5) & 0xFFFF;
        const char* ops[] = {"movn", "???", "movz", "movk"};
        if (hw == 0) {
            snprintf(buf, sizeof(buf), "%s\t%s, #0x%x", ops[opc], gprName(rd, sf), imm16);
        } else {
            snprintf(buf, sizeof(buf), "%s\t%s, #0x%x, lsl #%d", ops[opc], gprName(rd, sf), imm16, hw * 16);
        }
        return buf;
    }

    // BRK
    if ((instr & 0xFFE0001F) == 0xD4200000) {
        uint32_t imm16 = (instr >> 5) & 0xFFFF;
        snprintf(buf, sizeof(buf), "brk\t#%d", imm16);
        return buf;
    }

    // NOP
    if (instr == 0xD503201F) {
        return "nop";
    }

    // LSL/LSR/ASR register
    if ((instr & 0x7FE0FC00) == 0x1AC02000) {
        uint32_t op2 = (instr >> 10) & 3;
        const char* ops[] = {"lsl", "lsr", "asr", "ror"};
        snprintf(buf, sizeof(buf), "%s\t%s, %s, %s",
                 ops[op2], gprName(rd, sf), gprName(rn, sf), gprName(rm, sf));
        return buf;
    }

    // Unknown
    snprintf(buf, sizeof(buf), ".word\t0x%08x", instr);
    return buf;
}

void dumpCode(const uint8_t* code, size_t size) {
    std::cout << "Generated code (" << size << " bytes):\n";
    for (size_t i = 0; i < size; i += 4) {
        std::cout << std::hex << std::setfill('0') << std::setw(4) << i << ": ";
        if (i + 4 <= size) {
            uint32_t instr = *reinterpret_cast<const uint32_t*>(code + i);
            std::cout << std::setw(8) << instr << "  "
                      << std::dec << disassemble(instr, static_cast<uint32_t>(i)) << "\n";
        }
    }
    std::cout << std::dec;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    // Parse options
    bool dump_mode = false;
    int file_arg = 1;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--dump") {
            dump_mode = true;
            file_arg = i + 1;
        } else if (arg == "--help") {
            printUsage(argv[0]);
            return 0;
        } else if (arg[0] != '-') {
            file_arg = i;
            break;
        }
    }

    if (file_arg >= argc) {
        printUsage(argv[0]);
        return 1;
    }

    try {
        // Load WASM binary
        std::vector<uint8_t> wasm_bytes = readFile(argv[file_arg]);

        // Create engine and instantiate module
        Engine engine;
        auto instance_result = engine.instantiate(wasm_bytes.data(), wasm_bytes.size());

        if (!instance_result.ok()) {
            std::cerr << "Error: " << instance_result.error().message << "\n";
            return 1;
        }

        auto& instance = *instance_result.value();

        // Dump mode: show generated code for all functions
        if (dump_mode) {
            auto funcs = instance.exportedFunctions();
            for (const auto& fname : funcs) {
                const Export* exp = instance.findExport(fname);
                if (exp && exp->kind == ExternalKind::Function) {
                    auto [code, size] = instance.getCompiledFuncInfo(exp->index);
                    if (code) {
                        std::cout << "Function: " << fname << " (idx=" << exp->index << ")\n";
                        dumpCode(reinterpret_cast<const uint8_t*>(code), size);
                        std::cout << "\n";
                    }
                }
            }
            return 0;
        }

        // Determine function to call
        std::string func_name;
        int arg_start = file_arg + 1;

        if (arg_start < argc) {
            // Check if next arg is a function name or an argument
            std::string maybe_func = argv[arg_start];
            if (maybe_func.find(':') == std::string::npos && maybe_func[0] != '-') {
                func_name = maybe_func;
                arg_start++;
            }
        }

        // If no explicit function, try common entry points
        if (func_name.empty()) {
            if (instance.hasExport("_start")) {
                func_name = "_start";
            } else if (instance.hasExport("main")) {
                func_name = "main";
            } else {
                // List available functions
                auto funcs = instance.exportedFunctions();
                if (funcs.empty()) {
                    std::cerr << "Error: No exported functions found\n";
                    return 1;
                }
                std::cerr << "No default entry point. Available functions:\n";
                for (const auto& f : funcs) {
                    std::cerr << "  " << f << "\n";
                }
                return 1;
            }
        }

        // Parse arguments
        std::vector<Value> args;
        for (int i = arg_start; i < argc; ++i) {
            args.push_back(parseArg(argv[i]));
        }

        // Call function
        auto result = engine.invoke(instance, func_name, args);

        if (!result.ok()) {
            std::cerr << "Error: " << result.error().message << "\n";
            return 1;
        }

        // Print results
        for (const auto& val : *result) {
            printValue(val);
        }

        return 0;

    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 1;
    }
}
