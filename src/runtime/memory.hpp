#pragma once

#include <cstddef>
#include <cstdint>

namespace asmwasm {

// Linear memory with guard pages for bounds checking
class LinearMemory {
public:
    static constexpr size_t PAGE_SIZE = 65536;  // 64KB WASM pages
    static constexpr size_t GUARD_SIZE = 4ULL * 1024 * 1024 * 1024;  // 4GB guard
    static constexpr size_t MAX_MEMORY = 4ULL * 1024 * 1024 * 1024;  // 4GB max

    LinearMemory(uint32_t initial_pages, uint32_t max_pages);
    ~LinearMemory();

    LinearMemory(const LinearMemory&) = delete;
    LinearMemory& operator=(const LinearMemory&) = delete;
    LinearMemory(LinearMemory&&) noexcept;
    LinearMemory& operator=(LinearMemory&&) noexcept;

    // Memory access
    uint8_t* base() { return base_; }
    const uint8_t* base() const { return base_; }

    // Current size in bytes
    size_t size() const { return current_pages_ * PAGE_SIZE; }

    // Current size in pages
    uint32_t pageCount() const { return current_pages_; }

    // Maximum pages
    uint32_t maxPages() const { return max_pages_; }

    // Grow memory, returns old page count or -1 on failure
    int32_t grow(uint32_t delta_pages);

    // Bounds checking (for explicit checks)
    bool inBounds(uint32_t offset, uint32_t size) const {
        return static_cast<uint64_t>(offset) + size <= this->size();
    }

private:
    uint8_t* base_ = nullptr;
    uint8_t* reservation_ = nullptr;
    size_t reserved_size_ = 0;
    uint32_t current_pages_ = 0;
    uint32_t max_pages_ = 0;
};

}  // namespace asmwasm
