#pragma once

#include <cstdint>

namespace asmwasm {

// Validation constraints from WASM spec
struct ValidationConstraints {
    static constexpr uint32_t MAX_TYPES = 1000000;
    static constexpr uint32_t MAX_FUNCTIONS = 1000000;
    static constexpr uint32_t MAX_IMPORTS = 100000;
    static constexpr uint32_t MAX_EXPORTS = 100000;
    static constexpr uint32_t MAX_GLOBALS = 1000000;
    static constexpr uint32_t MAX_DATA_SEGMENTS = 100000;
    static constexpr uint32_t MAX_ELEMENT_SEGMENTS = 100000;
    static constexpr uint32_t MAX_TABLE_SIZE = 10000000;
    static constexpr uint32_t MAX_MEMORY_PAGES = 65536;  // 4GB
    static constexpr uint32_t MAX_LOCALS = 50000;
    static constexpr uint32_t MAX_PARAMS = 1000;
    static constexpr uint32_t MAX_RESULTS = 1000;
    static constexpr uint32_t MAX_BR_TABLE_SIZE = 100000;
};

}  // namespace asmwasm
