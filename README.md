# asmwasm

A WebAssembly JIT compiler for Apple Silicon, written in pure C++.

Compiles WebAssembly bytecode directly to ARM64 machine code using Apple's JIT APIs. No LLVM, no interpreter—just fast native execution.

## Features

- **JIT Compilation**: Direct WASM → ARM64 translation
- **Apple Silicon Native**: Uses `MAP_JIT`, `pthread_jit_write_protect_np()` for W^X compliance
- **Core WASM MVP Support**:
  - Types: i32, i64, f32, f64
  - Control flow: block, loop, if/else, br, br_if, return
  - Functions: parameters, locals, **recursive calls**
  - Globals: mutable and immutable
  - Memory: linear memory with load/store
  - Integer ops: add, sub, mul, div, rem, and, or, xor, shifts, comparisons
  - Float ops: add, sub, mul, div, comparisons

## Building

```bash
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j8
```

Requires:
- macOS on Apple Silicon (arm64)
- CMake 3.16+
- Clang with C++17 support

## Usage

```bash
# Run a function
./asmwasm module.wasm function_name [args...]

# Arguments use type:value format
./asmwasm examples/add.wasm add i32:5 i32:3
# Output: 8

# Dump generated ARM64 assembly
./asmwasm --dump examples/factorial.wasm factorial i32:5
```

## Examples

Convert WAT to WASM using [wabt](https://github.com/WebAssembly/wabt):
```bash
wat2wasm examples/factorial.wat -o examples/factorial.wasm
```

### Factorial
```wat
(module
  (func (export "factorial") (param i32) (result i32)
    (local i32)
    (local.set 1 (i32.const 1))
    (block $done
      (loop $loop
        (br_if $done (i32.eqz (local.get 0)))
        (local.set 1 (i32.mul (local.get 1) (local.get 0)))
        (local.set 0 (i32.sub (local.get 0) (i32.const 1)))
        (br $loop)))
    local.get 1))
```
```bash
./asmwasm examples/factorial.wasm factorial i32:10
# Output: 3628800
```

### Recursive Fibonacci
```wat
(module
  (func $fib (export "fib") (param i32) (result i32)
    local.get 0
    i32.const 1
    i32.le_s
    if (result i32)
      local.get 0
    else
      local.get 0
      i32.const 1
      i32.sub
      call $fib
      local.get 0
      i32.const 2
      i32.sub
      call $fib
      i32.add
    end))
```
```bash
./asmwasm examples/fib_recursive.wasm fib i32:20
# Output: 6765
```

### Globals
```bash
./asmwasm examples/globals.wasm increment
# Output: 1
./asmwasm examples/globals.wasm get_max
# Output: 100
```

## Architecture

```
asmwasm/
├── src/
│   ├── binary/          # WASM parser (LEB128, sections, opcodes)
│   ├── validation/      # Type checker
│   ├── compiler/        # Stack→register lowering, control flow
│   ├── codegen/arm64/   # ARM64 instruction encoding
│   ├── runtime/         # JIT memory (MAP_JIT), linear memory
│   └── vm/              # Execution engine
├── cli/                 # Command-line interface + disassembler
└── examples/            # WAT example files
```

### Register Convention

| Register | Purpose |
|----------|---------|
| X0 | Instance pointer (arg), return value |
| X1-X7 | Function arguments |
| X8 | Indirect call target |
| X9-X15 | Scratch (operand stack) |
| X16 | Memory base pointer |
| X17 | Memory size |
| X19 | Globals base pointer |
| X20 | Preserved instance pointer |
| X21 | Functions table pointer |
| X29 | Frame pointer |
| X30 | Link register |

## What's Not Implemented (Yet)

- `call_indirect` / tables
- Multi-value returns
- SIMD (v128)
- Imports/exports of host functions
- WASI
- Memory.grow/size
- Floating-point argument passing

## License

MIT
