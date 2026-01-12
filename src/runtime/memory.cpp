#include "runtime/memory.hpp"

#include <sys/mman.h>
#include <stdexcept>
#include <algorithm>

namespace asmwasm {

LinearMemory::LinearMemory(uint32_t initial_pages, uint32_t max_pages)
    : max_pages_(max_pages) {

    // Clamp max pages
    if (max_pages_ > MAX_MEMORY / PAGE_SIZE) {
        max_pages_ = MAX_MEMORY / PAGE_SIZE;
    }

    // Reserve virtual address space: max memory + guard region
    reserved_size_ = MAX_MEMORY + GUARD_SIZE;

    reservation_ = static_cast<uint8_t*>(mmap(
        nullptr,
        reserved_size_,
        PROT_NONE,  // No access initially
        MAP_PRIVATE | MAP_ANONYMOUS,
        -1,
        0
    ));

    if (reservation_ == MAP_FAILED) {
        throw std::runtime_error("Failed to reserve linear memory");
    }

    base_ = reservation_;

    // Make initial pages accessible
    if (initial_pages > 0) {
        size_t initial_size = static_cast<size_t>(initial_pages) * PAGE_SIZE;
        if (mprotect(base_, initial_size, PROT_READ | PROT_WRITE) != 0) {
            munmap(reservation_, reserved_size_);
            throw std::runtime_error("Failed to initialize linear memory");
        }
        current_pages_ = initial_pages;
    }

    // Guard pages remain PROT_NONE - any access traps with SIGSEGV
}

LinearMemory::~LinearMemory() {
    if (reservation_ != nullptr && reservation_ != MAP_FAILED) {
        munmap(reservation_, reserved_size_);
    }
}

LinearMemory::LinearMemory(LinearMemory&& other) noexcept
    : base_(other.base_),
      reservation_(other.reservation_),
      reserved_size_(other.reserved_size_),
      current_pages_(other.current_pages_),
      max_pages_(other.max_pages_) {
    other.base_ = nullptr;
    other.reservation_ = nullptr;
    other.reserved_size_ = 0;
    other.current_pages_ = 0;
    other.max_pages_ = 0;
}

LinearMemory& LinearMemory::operator=(LinearMemory&& other) noexcept {
    if (this != &other) {
        if (reservation_ != nullptr && reservation_ != MAP_FAILED) {
            munmap(reservation_, reserved_size_);
        }
        base_ = other.base_;
        reservation_ = other.reservation_;
        reserved_size_ = other.reserved_size_;
        current_pages_ = other.current_pages_;
        max_pages_ = other.max_pages_;
        other.base_ = nullptr;
        other.reservation_ = nullptr;
        other.reserved_size_ = 0;
        other.current_pages_ = 0;
        other.max_pages_ = 0;
    }
    return *this;
}

int32_t LinearMemory::grow(uint32_t delta_pages) {
    uint32_t old_pages = current_pages_;
    uint64_t new_pages = static_cast<uint64_t>(current_pages_) + delta_pages;

    if (new_pages > max_pages_ || new_pages > MAX_MEMORY / PAGE_SIZE) {
        return -1;
    }

    size_t old_size = static_cast<size_t>(old_pages) * PAGE_SIZE;
    size_t new_size = static_cast<size_t>(new_pages) * PAGE_SIZE;

    // Make new pages accessible
    if (new_size > old_size) {
        if (mprotect(base_ + old_size, new_size - old_size,
                     PROT_READ | PROT_WRITE) != 0) {
            return -1;
        }
    }

    current_pages_ = static_cast<uint32_t>(new_pages);
    return static_cast<int32_t>(old_pages);
}

}  // namespace asmwasm
