#include "runtime/jit_memory.hpp"

#include <sys/mman.h>
#include <pthread.h>
#include <libkern/OSCacheControl.h>
#include <stdexcept>

namespace asmwasm {

namespace {

size_t alignUp(size_t value, size_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

}  // namespace

JITMemoryRegion::JITMemoryRegion(size_t size)
    : capacity_(alignUp(size, PAGE_SIZE)) {

    // Allocate RWX memory with MAP_JIT flag
    // On Apple Silicon, this starts as R-X for all threads
    // Use pthread_jit_write_protect_np to toggle W permission
    base_ = mmap(
        nullptr,
        capacity_,
        PROT_READ | PROT_WRITE | PROT_EXEC,
        MAP_PRIVATE | MAP_ANONYMOUS | MAP_JIT,
        -1,
        0
    );

    if (base_ == MAP_FAILED) {
        throw std::runtime_error("Failed to allocate JIT memory");
    }
}

JITMemoryRegion::~JITMemoryRegion() {
    if (base_ != nullptr && base_ != MAP_FAILED) {
        munmap(base_, capacity_);
    }
}

JITMemoryRegion::JITMemoryRegion(JITMemoryRegion&& other) noexcept
    : base_(other.base_),
      capacity_(other.capacity_),
      write_offset_(other.write_offset_) {
    other.base_ = nullptr;
    other.capacity_ = 0;
    other.write_offset_ = 0;
}

JITMemoryRegion& JITMemoryRegion::operator=(JITMemoryRegion&& other) noexcept {
    if (this != &other) {
        if (base_ != nullptr && base_ != MAP_FAILED) {
            munmap(base_, capacity_);
        }
        base_ = other.base_;
        capacity_ = other.capacity_;
        write_offset_ = other.write_offset_;
        other.base_ = nullptr;
        other.capacity_ = 0;
        other.write_offset_ = 0;
    }
    return *this;
}

void* JITMemoryRegion::allocate(size_t size, size_t alignment) {
    size_t aligned_offset = alignUp(write_offset_, alignment);

    if (aligned_offset + size > capacity_) {
        return nullptr;  // Out of memory
    }

    void* result = static_cast<uint8_t*>(base_) + aligned_offset;
    write_offset_ = aligned_offset + size;

    return result;
}

JITWriteGuard::JITWriteGuard() {
    // Enable write permission for this thread's JIT memory
    pthread_jit_write_protect_np(0);
}

JITWriteGuard::~JITWriteGuard() {
    // Disable write, enable execute for this thread
    pthread_jit_write_protect_np(1);
}

void invalidateICache(void* addr, size_t size) {
    sys_icache_invalidate(addr, size);
}

}  // namespace asmwasm
