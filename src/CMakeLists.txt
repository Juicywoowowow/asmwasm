set(ASMWASM_SOURCES
    # Common
    common/types.cpp
    common/error.cpp

    # Binary parsing
    binary/reader.cpp
    binary/module.cpp
    binary/parser.cpp
    binary/opcodes.cpp

    # Validation
    validation/validator.cpp
    validation/type_checker.cpp

    # Compiler
    compiler/compiler.cpp
    compiler/ir.cpp
    compiler/regalloc.cpp
    compiler/stack_lowering.cpp
    compiler/control_flow.cpp

    # Code generation (ARM64)
    codegen/arm64/emitter.cpp
    codegen/arm64/registers.cpp
    codegen/arm64/encoder.cpp
    codegen/arm64/relocations.cpp

    # Runtime
    runtime/jit_memory.cpp
    runtime/memory.cpp
    runtime/instance.cpp

    # VM
    vm/engine.cpp
)

add_library(asmwasm_lib STATIC ${ASMWASM_SOURCES})

target_include_directories(asmwasm_lib PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src
)
