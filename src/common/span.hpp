#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace asmwasm {

// Minimal span implementation for C++17 compatibility
template<typename T>
class Span {
public:
    using element_type = T;
    using value_type = std::remove_cv_t<T>;
    using size_type = size_t;
    using pointer = T*;
    using const_pointer = const T*;
    using reference = T&;
    using const_reference = const T&;
    using iterator = pointer;
    using const_iterator = const_pointer;

    constexpr Span() noexcept : data_(nullptr), size_(0) {}

    constexpr Span(pointer data, size_type size) noexcept
        : data_(data), size_(size) {}

    template<size_t N>
    constexpr Span(T (&arr)[N]) noexcept : data_(arr), size_(N) {}

    template<typename Container>
    constexpr Span(Container& c) noexcept
        : data_(c.data()), size_(c.size()) {}

    constexpr pointer data() const noexcept { return data_; }
    constexpr size_type size() const noexcept { return size_; }
    constexpr bool empty() const noexcept { return size_ == 0; }

    constexpr reference operator[](size_type idx) const { return data_[idx]; }

    constexpr reference front() const { return data_[0]; }
    constexpr reference back() const { return data_[size_ - 1]; }

    constexpr iterator begin() const noexcept { return data_; }
    constexpr iterator end() const noexcept { return data_ + size_; }
    constexpr const_iterator cbegin() const noexcept { return data_; }
    constexpr const_iterator cend() const noexcept { return data_ + size_; }

    constexpr Span<T> subspan(size_type offset) const {
        return Span<T>(data_ + offset, size_ - offset);
    }

    constexpr Span<T> subspan(size_type offset, size_type count) const {
        return Span<T>(data_ + offset, count);
    }

    constexpr Span<T> first(size_type count) const {
        return Span<T>(data_, count);
    }

    constexpr Span<T> last(size_type count) const {
        return Span<T>(data_ + size_ - count, count);
    }

private:
    pointer data_;
    size_type size_;
};

template<typename T>
Span(T*, size_t) -> Span<T>;

template<typename Container>
Span(Container&) -> Span<typename Container::value_type>;

}  // namespace asmwasm
