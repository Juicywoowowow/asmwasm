#pragma once

#include "common/endian.hpp"
#include "common/error.hpp"
#include "common/result.hpp"
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace asmwasm {

class Reader {
public:
    Reader(const uint8_t* data, size_t size)
        : data_(data), size_(size), pos_(0) {}

    size_t position() const { return pos_; }
    size_t remaining() const { return size_ - pos_; }
    bool eof() const { return pos_ >= size_; }

    const uint8_t* current() const { return data_ + pos_; }
    const uint8_t* data() const { return data_; }
    size_t size() const { return size_; }

    void skip(size_t count) { pos_ += count; }
    void seek(size_t pos) { pos_ = pos; }

    Result<uint8_t> readByte() {
        if (pos_ >= size_) {
            return Error(ErrorCode::UnexpectedEnd, "unexpected end of input", pos_);
        }
        return data_[pos_++];
    }

    Result<uint32_t> readU32() {
        if (pos_ + 4 > size_) {
            return Error(ErrorCode::UnexpectedEnd, "unexpected end of input", pos_);
        }
        uint32_t value = readLE32(data_ + pos_);
        pos_ += 4;
        return value;
    }

    Result<uint64_t> readU64() {
        if (pos_ + 8 > size_) {
            return Error(ErrorCode::UnexpectedEnd, "unexpected end of input", pos_);
        }
        uint64_t value = readLE64(data_ + pos_);
        pos_ += 8;
        return value;
    }

    Result<float> readF32() {
        if (pos_ + 4 > size_) {
            return Error(ErrorCode::UnexpectedEnd, "unexpected end of input", pos_);
        }
        float value = asmwasm::readF32(data_ + pos_);
        pos_ += 4;
        return value;
    }

    Result<double> readF64() {
        if (pos_ + 8 > size_) {
            return Error(ErrorCode::UnexpectedEnd, "unexpected end of input", pos_);
        }
        double value = asmwasm::readF64(data_ + pos_);
        pos_ += 8;
        return value;
    }

    // LEB128 unsigned 32-bit
    Result<uint32_t> readVarU32() {
        uint32_t result = 0;
        uint32_t shift = 0;
        uint8_t byte;

        do {
            if (pos_ >= size_) {
                return Error(ErrorCode::UnexpectedEnd, "unexpected end of LEB128", pos_);
            }
            byte = data_[pos_++];
            if (shift == 28 && (byte & 0xF0) != 0) {
                return Error(ErrorCode::InvalidLEB128, "LEB128 overflow", pos_);
            }
            result |= static_cast<uint32_t>(byte & 0x7F) << shift;
            shift += 7;
        } while (byte & 0x80);

        return result;
    }

    // LEB128 unsigned 64-bit
    Result<uint64_t> readVarU64() {
        uint64_t result = 0;
        uint32_t shift = 0;
        uint8_t byte;

        do {
            if (pos_ >= size_) {
                return Error(ErrorCode::UnexpectedEnd, "unexpected end of LEB128", pos_);
            }
            byte = data_[pos_++];
            if (shift == 63 && (byte & 0xFE) != 0) {
                return Error(ErrorCode::InvalidLEB128, "LEB128 overflow", pos_);
            }
            result |= static_cast<uint64_t>(byte & 0x7F) << shift;
            shift += 7;
        } while (byte & 0x80);

        return result;
    }

    // LEB128 signed 32-bit
    Result<int32_t> readVarI32() {
        int32_t result = 0;
        uint32_t shift = 0;
        uint8_t byte;

        do {
            if (pos_ >= size_) {
                return Error(ErrorCode::UnexpectedEnd, "unexpected end of LEB128", pos_);
            }
            byte = data_[pos_++];
            result |= static_cast<int32_t>(byte & 0x7F) << shift;
            shift += 7;
        } while (byte & 0x80);

        // Sign extend
        if (shift < 32 && (byte & 0x40)) {
            result |= static_cast<int32_t>(-1) << shift;
        }

        return result;
    }

    // LEB128 signed 64-bit
    Result<int64_t> readVarI64() {
        int64_t result = 0;
        uint32_t shift = 0;
        uint8_t byte;

        do {
            if (pos_ >= size_) {
                return Error(ErrorCode::UnexpectedEnd, "unexpected end of LEB128", pos_);
            }
            byte = data_[pos_++];
            result |= static_cast<int64_t>(byte & 0x7F) << shift;
            shift += 7;
        } while (byte & 0x80);

        // Sign extend
        if (shift < 64 && (byte & 0x40)) {
            result |= static_cast<int64_t>(-1) << shift;
        }

        return result;
    }

    Result<std::string> readName() {
        auto len_result = readVarU32();
        if (!len_result.ok()) return len_result.error();
        uint32_t len = *len_result;

        if (pos_ + len > size_) {
            return Error(ErrorCode::UnexpectedEnd, "name length exceeds input", pos_);
        }

        std::string name(reinterpret_cast<const char*>(data_ + pos_), len);
        pos_ += len;
        return name;
    }

    Result<std::vector<uint8_t>> readBytes(size_t count) {
        if (pos_ + count > size_) {
            return Error(ErrorCode::UnexpectedEnd, "byte count exceeds input", pos_);
        }
        std::vector<uint8_t> bytes(data_ + pos_, data_ + pos_ + count);
        pos_ += count;
        return bytes;
    }

    // Read a fixed number of bytes without copying
    const uint8_t* peekBytes(size_t count) const {
        if (pos_ + count > size_) return nullptr;
        return data_ + pos_;
    }

    template<typename T, typename ReadFunc>
    Result<std::vector<T>> readVector(ReadFunc&& readItem) {
        auto count_result = readVarU32();
        if (!count_result.ok()) return count_result.error();
        uint32_t count = *count_result;

        std::vector<T> items;
        items.reserve(count);

        for (uint32_t i = 0; i < count; ++i) {
            auto item_result = readItem(*this);
            if (!item_result.ok()) return item_result.error();
            items.push_back(std::move(*item_result));
        }

        return items;
    }

private:
    const uint8_t* data_;
    size_t size_;
    size_t pos_;
};

}  // namespace asmwasm
