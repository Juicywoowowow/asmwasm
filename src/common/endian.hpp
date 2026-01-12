#pragma once

#include <cstdint>
#include <cstring>

namespace asmwasm {

// WASM uses little-endian encoding

inline uint16_t readLE16(const uint8_t* ptr) {
    return static_cast<uint16_t>(ptr[0]) |
           (static_cast<uint16_t>(ptr[1]) << 8);
}

inline uint32_t readLE32(const uint8_t* ptr) {
    return static_cast<uint32_t>(ptr[0]) |
           (static_cast<uint32_t>(ptr[1]) << 8) |
           (static_cast<uint32_t>(ptr[2]) << 16) |
           (static_cast<uint32_t>(ptr[3]) << 24);
}

inline uint64_t readLE64(const uint8_t* ptr) {
    return static_cast<uint64_t>(ptr[0]) |
           (static_cast<uint64_t>(ptr[1]) << 8) |
           (static_cast<uint64_t>(ptr[2]) << 16) |
           (static_cast<uint64_t>(ptr[3]) << 24) |
           (static_cast<uint64_t>(ptr[4]) << 32) |
           (static_cast<uint64_t>(ptr[5]) << 40) |
           (static_cast<uint64_t>(ptr[6]) << 48) |
           (static_cast<uint64_t>(ptr[7]) << 56);
}

inline float readF32(const uint8_t* ptr) {
    uint32_t bits = readLE32(ptr);
    float value;
    std::memcpy(&value, &bits, sizeof(float));
    return value;
}

inline double readF64(const uint8_t* ptr) {
    uint64_t bits = readLE64(ptr);
    double value;
    std::memcpy(&value, &bits, sizeof(double));
    return value;
}

inline void writeLE16(uint8_t* ptr, uint16_t value) {
    ptr[0] = static_cast<uint8_t>(value);
    ptr[1] = static_cast<uint8_t>(value >> 8);
}

inline void writeLE32(uint8_t* ptr, uint32_t value) {
    ptr[0] = static_cast<uint8_t>(value);
    ptr[1] = static_cast<uint8_t>(value >> 8);
    ptr[2] = static_cast<uint8_t>(value >> 16);
    ptr[3] = static_cast<uint8_t>(value >> 24);
}

inline void writeLE64(uint8_t* ptr, uint64_t value) {
    ptr[0] = static_cast<uint8_t>(value);
    ptr[1] = static_cast<uint8_t>(value >> 8);
    ptr[2] = static_cast<uint8_t>(value >> 16);
    ptr[3] = static_cast<uint8_t>(value >> 24);
    ptr[4] = static_cast<uint8_t>(value >> 32);
    ptr[5] = static_cast<uint8_t>(value >> 40);
    ptr[6] = static_cast<uint8_t>(value >> 48);
    ptr[7] = static_cast<uint8_t>(value >> 56);
}

inline void writeF32(uint8_t* ptr, float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof(float));
    writeLE32(ptr, bits);
}

inline void writeF64(uint8_t* ptr, double value) {
    uint64_t bits;
    std::memcpy(&bits, &value, sizeof(double));
    writeLE64(ptr, bits);
}

}  // namespace asmwasm
