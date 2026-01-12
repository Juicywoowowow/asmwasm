#pragma once

#include <cstddef>
#include <cstdint>

namespace asmwasm {

// JIT memory region using Apple's MAP_JIT
class JITMemoryRegion {
public:
    static constexpr size_t DEFAULT_SIZE = 64 * 1024 * 1024;  // 64MB
    static constexpr size_t PAGE_SIZE = 16384;  // 16KB on Apple Silicon

    explicit JITMemoryRegion(size_t size = DEFAULT_SIZE);
    ~JITMemoryRegion();

    JITMemoryRegion(const JITMemoryRegion&) = delete;
    JITMemoryRegion& operator=(const JITMemoryRegion&) = delete;
    JITMemoryRegion(JITMemoryRegion&&) noexcept;
    JITMemoryRegion& operator=(JITMemoryRegion&&) noexcept;

    // Allocate memory for JIT code
    void* allocate(size_t size, size_t alignment = 16);

    // Get current write offset
    size_t currentOffset() const { return write_offset_; }

    // Get base address
    void* base() const { return base_; }

    // Get capacity
    size_t capacity() const { return capacity_; }

    // Reset allocator (keeps memory mapped)
    void reset() { write_offset_ = 0; }

private:
    void* base_ = nullptr;
    size_t capacity_ = 0;
    size_t write_offset_ = 0;
};

// RAII guard for W^X switching
// Enables writing to JIT memory for the current thread
class JITWriteGuard {
public:
    JITWriteGuard();
    ~JITWriteGuard();

    JITWriteGuard(const JITWriteGuard&) = delete;
    JITWriteGuard& operator=(const JITWriteGuard&) = delete;
};

// Invalidate instruction cache after writing code
void invalidateICache(void* addr, size_t size);

}  // namespace asmwasm
