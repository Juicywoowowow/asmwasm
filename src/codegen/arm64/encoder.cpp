#include "codegen/arm64/encoder.hpp"
#include <cassert>

namespace asmwasm::arm64 {

// Helper macros for encoding
#define SF(is64) ((is64) ? 1u : 0u)
#define RD(r) (regNum(r))
#define RN(r) (regNum(r) << 5)
#define RM(r) (regNum(r) << 16)
#define RA(r) (regNum(r) << 10)

// Data processing - immediate

uint32_t Encoder::addImm(GPR rd, GPR rn, uint32_t imm12, bool is64bit) {
    assert(imm12 <= 0xFFF);
    return (SF(is64bit) << 31) | (0b0010001 << 24) |
           (imm12 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::subImm(GPR rd, GPR rn, uint32_t imm12, bool is64bit) {
    assert(imm12 <= 0xFFF);
    return (SF(is64bit) << 31) | (0b1010001 << 24) |
           (imm12 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::cmpImm(GPR rn, uint32_t imm12, bool is64bit) {
    return subImm(GPR::XZR, rn, imm12, is64bit) | (1 << 29);  // Set S flag
}

// Bitmask immediate encoding is complex - we'll use simple cases
uint32_t Encoder::andImm(GPR rd, GPR rn, uint64_t imm, bool is64bit) {
    // Simplified: only handle 0xFF, 0xFFFF, etc.
    // Full implementation needs logical immediate encoder
    (void)is64bit; (void)imm;
    // Fallback: use register version
    return 0;  // Not implemented - use andReg
}

uint32_t Encoder::orrImm(GPR rd, GPR rn, uint64_t imm, bool is64bit) {
    (void)rd; (void)rn; (void)imm; (void)is64bit;
    return 0;  // Not implemented - use orrReg
}

// Data processing - register

uint32_t Encoder::addReg(GPR rd, GPR rn, GPR rm, bool is64bit) {
    return (SF(is64bit) << 31) | (0b0001011 << 24) | RM(rm) | RN(rn) | RD(rd);
}

uint32_t Encoder::subReg(GPR rd, GPR rn, GPR rm, bool is64bit) {
    return (SF(is64bit) << 31) | (0b1001011 << 24) | RM(rm) | RN(rn) | RD(rd);
}

uint32_t Encoder::mul(GPR rd, GPR rn, GPR rm, bool is64bit) {
    // MADD Rd, Rn, Rm, XZR
    return (SF(is64bit) << 31) | (0b0011011 << 24) | RM(rm) |
           (0u << 15) | RA(GPR::XZR) | RN(rn) | RD(rd);
}

uint32_t Encoder::sdiv(GPR rd, GPR rn, GPR rm, bool is64bit) {
    return (SF(is64bit) << 31) | (0b0011010110 << 21) | RM(rm) |
           (0b000011 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::udiv(GPR rd, GPR rn, GPR rm, bool is64bit) {
    return (SF(is64bit) << 31) | (0b0011010110 << 21) | RM(rm) |
           (0b000010 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::msub(GPR rd, GPR rn, GPR rm, GPR ra, bool is64bit) {
    return (SF(is64bit) << 31) | (0b0011011 << 24) | RM(rm) |
           (1u << 15) | RA(ra) | RN(rn) | RD(rd);
}

// Logical operations

uint32_t Encoder::andReg(GPR rd, GPR rn, GPR rm, bool is64bit) {
    return (SF(is64bit) << 31) | (0b0001010 << 24) | RM(rm) | RN(rn) | RD(rd);
}

uint32_t Encoder::orrReg(GPR rd, GPR rn, GPR rm, bool is64bit) {
    return (SF(is64bit) << 31) | (0b0101010 << 24) | RM(rm) | RN(rn) | RD(rd);
}

uint32_t Encoder::eorReg(GPR rd, GPR rn, GPR rm, bool is64bit) {
    return (SF(is64bit) << 31) | (0b1001010 << 24) | RM(rm) | RN(rn) | RD(rd);
}

// Shifts

uint32_t Encoder::lslReg(GPR rd, GPR rn, GPR rm, bool is64bit) {
    // LSLV
    return (SF(is64bit) << 31) | (0b0011010110 << 21) | RM(rm) |
           (0b001000 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::lsrReg(GPR rd, GPR rn, GPR rm, bool is64bit) {
    // LSRV
    return (SF(is64bit) << 31) | (0b0011010110 << 21) | RM(rm) |
           (0b001001 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::asrReg(GPR rd, GPR rn, GPR rm, bool is64bit) {
    // ASRV
    return (SF(is64bit) << 31) | (0b0011010110 << 21) | RM(rm) |
           (0b001010 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::rorReg(GPR rd, GPR rn, GPR rm, bool is64bit) {
    // RORV
    return (SF(is64bit) << 31) | (0b0011010110 << 21) | RM(rm) |
           (0b001011 << 10) | RN(rn) | RD(rd);
}

// Bit manipulation

uint32_t Encoder::clz(GPR rd, GPR rn, bool is64bit) {
    return (SF(is64bit) << 31) | (0b1011010110 << 21) |
           (0b000100 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::rbit(GPR rd, GPR rn, bool is64bit) {
    return (SF(is64bit) << 31) | (0b1011010110 << 21) |
           (0b000000 << 10) | RN(rn) | RD(rd);
}

// Load/Store

uint32_t Encoder::ldrOffset(GPR rt, GPR rn, int32_t offset, bool is64bit) {
    uint32_t size = is64bit ? 3 : 2;
    uint32_t scale = is64bit ? 8 : 4;
    assert((offset % scale) == 0 && "Offset must be aligned");
    uint32_t imm12 = static_cast<uint32_t>(offset / scale) & 0xFFF;
    return (size << 30) | (0b111001 << 24) | (0b01 << 22) |
           (imm12 << 10) | RN(rn) | RD(rt);
}

uint32_t Encoder::ldrReg(GPR rt, GPR rn, GPR rm, bool is64bit) {
    uint32_t size = is64bit ? 3 : 2;
    return (size << 30) | (0b111000 << 24) | (0b01 << 22) | (1 << 21) |
           RM(rm) | (0b011 << 13) | (0 << 12) | (0b10 << 10) | RN(rn) | RD(rt);
}

uint32_t Encoder::ldrswOffset(GPR rt, GPR rn, int32_t offset) {
    assert((offset % 4) == 0);
    uint32_t imm12 = static_cast<uint32_t>(offset / 4) & 0xFFF;
    return (0b10 << 30) | (0b111001 << 24) | (0b10 << 22) |
           (imm12 << 10) | RN(rn) | RD(rt);
}

uint32_t Encoder::ldrhOffset(GPR rt, GPR rn, int32_t offset) {
    assert((offset % 2) == 0);
    uint32_t imm12 = static_cast<uint32_t>(offset / 2) & 0xFFF;
    return (0b01 << 30) | (0b111001 << 24) | (0b01 << 22) |
           (imm12 << 10) | RN(rn) | RD(rt);
}

uint32_t Encoder::ldrshOffset32(GPR rt, GPR rn, int32_t offset) {
    assert((offset % 2) == 0);
    uint32_t imm12 = static_cast<uint32_t>(offset / 2) & 0xFFF;
    return (0b01 << 30) | (0b111001 << 24) | (0b11 << 22) |
           (imm12 << 10) | RN(rn) | RD(rt);
}

uint32_t Encoder::ldrbOffset(GPR rt, GPR rn, int32_t offset) {
    uint32_t imm12 = static_cast<uint32_t>(offset) & 0xFFF;
    return (0b00 << 30) | (0b111001 << 24) | (0b01 << 22) |
           (imm12 << 10) | RN(rn) | RD(rt);
}

uint32_t Encoder::ldrsbOffset32(GPR rt, GPR rn, int32_t offset) {
    uint32_t imm12 = static_cast<uint32_t>(offset) & 0xFFF;
    return (0b00 << 30) | (0b111001 << 24) | (0b11 << 22) |
           (imm12 << 10) | RN(rn) | RD(rt);
}

uint32_t Encoder::strOffset(GPR rt, GPR rn, int32_t offset, bool is64bit) {
    uint32_t size = is64bit ? 3 : 2;
    uint32_t scale = is64bit ? 8 : 4;
    assert((offset % scale) == 0);
    uint32_t imm12 = static_cast<uint32_t>(offset / scale) & 0xFFF;
    return (size << 30) | (0b111001 << 24) | (0b00 << 22) |
           (imm12 << 10) | RN(rn) | RD(rt);
}

uint32_t Encoder::strReg(GPR rt, GPR rn, GPR rm, bool is64bit) {
    uint32_t size = is64bit ? 3 : 2;
    return (size << 30) | (0b111000 << 24) | (0b00 << 22) | (1 << 21) |
           RM(rm) | (0b011 << 13) | (0 << 12) | (0b10 << 10) | RN(rn) | RD(rt);
}

uint32_t Encoder::strhOffset(GPR rt, GPR rn, int32_t offset) {
    assert((offset % 2) == 0);
    uint32_t imm12 = static_cast<uint32_t>(offset / 2) & 0xFFF;
    return (0b01 << 30) | (0b111001 << 24) | (0b00 << 22) |
           (imm12 << 10) | RN(rn) | RD(rt);
}

uint32_t Encoder::strbOffset(GPR rt, GPR rn, int32_t offset) {
    uint32_t imm12 = static_cast<uint32_t>(offset) & 0xFFF;
    return (0b00 << 30) | (0b111001 << 24) | (0b00 << 22) |
           (imm12 << 10) | RN(rn) | RD(rt);
}

// Load/Store pair

uint32_t Encoder::stpPre(GPR rt1, GPR rt2, GPR rn, int32_t offset) {
    assert((offset % 8) == 0);
    int32_t imm7 = (offset / 8) & 0x7F;
    // STP pre-index: opc=10, 101, V=0, 011 (pre-index), L=0 (store)
    // bits 29-22 = 10100110
    return (0b10 << 30) | (0b101001 << 24) | (0b10 << 22) |
           (static_cast<uint32_t>(imm7) << 15) | (regNum(rt2) << 10) |
           RN(rn) | RD(rt1);
}

uint32_t Encoder::ldpPost(GPR rt1, GPR rt2, GPR rn, int32_t offset) {
    assert((offset % 8) == 0);
    int32_t imm7 = (offset / 8) & 0x7F;
    return (0b10 << 30) | (0b101000 << 24) | (0b11 << 22) |
           (static_cast<uint32_t>(imm7) << 15) | (regNum(rt2) << 10) |
           RN(rn) | RD(rt1);
}

// Branches

uint32_t Encoder::b(int32_t offset_bytes) {
    assert((offset_bytes & 3) == 0);
    int32_t imm26 = offset_bytes >> 2;
    return (0b000101 << 26) | (static_cast<uint32_t>(imm26) & 0x3FFFFFF);
}

uint32_t Encoder::bl(int32_t offset_bytes) {
    assert((offset_bytes & 3) == 0);
    int32_t imm26 = offset_bytes >> 2;
    return (0b100101 << 26) | (static_cast<uint32_t>(imm26) & 0x3FFFFFF);
}

uint32_t Encoder::bCond(Cond cond, int32_t offset_bytes) {
    assert((offset_bytes & 3) == 0);
    int32_t imm19 = offset_bytes >> 2;
    return (0b01010100 << 24) | ((static_cast<uint32_t>(imm19) & 0x7FFFF) << 5) |
           static_cast<uint32_t>(cond);
}

uint32_t Encoder::cbz(GPR rt, int32_t offset_bytes, bool is64bit) {
    assert((offset_bytes & 3) == 0);
    int32_t imm19 = offset_bytes >> 2;
    return (SF(is64bit) << 31) | (0b0110100 << 24) |
           ((static_cast<uint32_t>(imm19) & 0x7FFFF) << 5) | RD(rt);
}

uint32_t Encoder::cbnz(GPR rt, int32_t offset_bytes, bool is64bit) {
    assert((offset_bytes & 3) == 0);
    int32_t imm19 = offset_bytes >> 2;
    return (SF(is64bit) << 31) | (0b0110101 << 24) |
           ((static_cast<uint32_t>(imm19) & 0x7FFFF) << 5) | RD(rt);
}

uint32_t Encoder::br(GPR rn) {
    return (0b1101011 << 25) | (0b0000 << 21) | (0b11111 << 16) |
           RN(rn) | (0b00000 << 0);
}

uint32_t Encoder::blr(GPR rn) {
    return (0b1101011 << 25) | (0b0001 << 21) | (0b11111 << 16) |
           RN(rn) | (0b00000 << 0);
}

uint32_t Encoder::ret(GPR rn) {
    return (0b1101011 << 25) | (0b0010 << 21) | (0b11111 << 16) |
           RN(rn) | (0b00000 << 0);
}

// Move

uint32_t Encoder::movReg(GPR rd, GPR rm, bool is64bit) {
    return orrReg(rd, GPR::XZR, rm, is64bit);
}

uint32_t Encoder::movz(GPR rd, uint16_t imm16, uint8_t shift, bool is64bit) {
    assert(shift == 0 || shift == 16 || shift == 32 || shift == 48);
    uint32_t hw = shift / 16;
    return (SF(is64bit) << 31) | (0b10100101 << 23) | (hw << 21) |
           (static_cast<uint32_t>(imm16) << 5) | RD(rd);
}

uint32_t Encoder::movk(GPR rd, uint16_t imm16, uint8_t shift, bool is64bit) {
    assert(shift == 0 || shift == 16 || shift == 32 || shift == 48);
    uint32_t hw = shift / 16;
    return (SF(is64bit) << 31) | (0b11100101 << 23) | (hw << 21) |
           (static_cast<uint32_t>(imm16) << 5) | RD(rd);
}

uint32_t Encoder::movn(GPR rd, uint16_t imm16, uint8_t shift, bool is64bit) {
    assert(shift == 0 || shift == 16 || shift == 32 || shift == 48);
    uint32_t hw = shift / 16;
    return (SF(is64bit) << 31) | (0b00100101 << 23) | (hw << 21) |
           (static_cast<uint32_t>(imm16) << 5) | RD(rd);
}

// Comparison

uint32_t Encoder::cmpReg(GPR rn, GPR rm, bool is64bit) {
    // SUBS XZR, Rn, Rm
    return (SF(is64bit) << 31) | (0b1101011 << 24) | RM(rm) | RN(rn) | RD(GPR::XZR);
}

uint32_t Encoder::tstReg(GPR rn, GPR rm, bool is64bit) {
    // ANDS XZR, Rn, Rm
    return (SF(is64bit) << 31) | (0b1101010 << 24) | RM(rm) | RN(rn) | RD(GPR::XZR);
}

// Conditional select

uint32_t Encoder::csel(GPR rd, GPR rn, GPR rm, Cond cond, bool is64bit) {
    return (SF(is64bit) << 31) | (0b0011010100 << 21) | RM(rm) |
           (static_cast<uint32_t>(cond) << 12) | RN(rn) | RD(rd);
}

uint32_t Encoder::cset(GPR rd, Cond cond, bool is64bit) {
    // CSINC Rd, XZR, XZR, !cond
    Cond invCond = static_cast<Cond>(static_cast<uint8_t>(cond) ^ 1);
    return (SF(is64bit) << 31) | (0b0011010100 << 21) | RM(GPR::XZR) |
           (static_cast<uint32_t>(invCond) << 12) | (1 << 10) |
           RN(GPR::XZR) | RD(rd);
}

// Extensions

uint32_t Encoder::sxtb(GPR rd, GPR rn, bool is64bit) {
    // SBFM Rd, Rn, #0, #7
    return (SF(is64bit) << 31) | (0b00100110 << 23) | (SF(is64bit) << 22) |
           (0 << 16) | (7 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::sxth(GPR rd, GPR rn, bool is64bit) {
    // SBFM Rd, Rn, #0, #15
    return (SF(is64bit) << 31) | (0b00100110 << 23) | (SF(is64bit) << 22) |
           (0 << 16) | (15 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::sxtw(GPR rd, GPR rn) {
    // SBFM Xd, Xn, #0, #31
    return (1 << 31) | (0b00100110 << 23) | (1 << 22) |
           (0 << 16) | (31 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::uxtb(GPR rd, GPR rn) {
    // AND Wd, Wn, #0xFF
    // UBFM Wd, Wn, #0, #7
    return (0b0101001100 << 22) | (0 << 16) | (7 << 10) | RN(rn) | RD(rd);
}

uint32_t Encoder::uxth(GPR rd, GPR rn) {
    // UBFM Wd, Wn, #0, #15
    return (0b0101001100 << 22) | (0 << 16) | (15 << 10) | RN(rn) | RD(rd);
}

// Floating-point operations

uint32_t Encoder::fadd(FPR rd, FPR rn, FPR rm, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (regNum(rm) << 16) | (0b001010 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fsub(FPR rd, FPR rn, FPR rm, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (regNum(rm) << 16) | (0b001110 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fmul(FPR rd, FPR rn, FPR rm, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (regNum(rm) << 16) | (0b000010 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fdiv(FPR rd, FPR rn, FPR rm, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (regNum(rm) << 16) | (0b000110 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fabs(FPR rd, FPR rn, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (0b0000001 << 14) | (0b10000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fneg(FPR rd, FPR rn, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (0b0000010 << 14) | (0b10000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fsqrt(FPR rd, FPR rn, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (0b0000011 << 14) | (0b10000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fmin(FPR rd, FPR rn, FPR rm, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (regNum(rm) << 16) | (0b010110 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fmax(FPR rd, FPR rn, FPR rm, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (regNum(rm) << 16) | (0b010010 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fcmp(FPR rn, FPR rm, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (regNum(rm) << 16) | (0b001000 << 10) | (regNum(rn) << 5) | (0b00000);
}

uint32_t Encoder::fmovReg(FPR rd, FPR rn, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (0b0000000 << 14) | (0b10000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fmovToGP(GPR rd, FPR rn, bool is64bit) {
    uint32_t sf = is64bit ? 1 : 0;
    uint32_t ftype = is64bit ? 1 : 0;
    return (sf << 31) | (0b00111100 << 23) | (ftype << 22) | (1 << 21) |
           (0b00110 << 16) | (0b000000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fmovFromGP(FPR rd, GPR rn, bool is64bit) {
    uint32_t sf = is64bit ? 1 : 0;
    uint32_t ftype = is64bit ? 1 : 0;
    return (sf << 31) | (0b00111100 << 23) | (ftype << 22) | (1 << 21) |
           (0b00111 << 16) | (0b000000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

// FP Load/Store

uint32_t Encoder::fldrOffset(FPR rt, GPR rn, int32_t offset, bool is64bit) {
    uint32_t size = is64bit ? 3 : 2;
    uint32_t scale = is64bit ? 8 : 4;
    assert((offset % scale) == 0);
    uint32_t imm12 = static_cast<uint32_t>(offset / scale) & 0xFFF;
    return (size << 30) | (0b111101 << 24) | (0b01 << 22) |
           (imm12 << 10) | RN(rn) | regNum(rt);
}

uint32_t Encoder::fstrOffset(FPR rt, GPR rn, int32_t offset, bool is64bit) {
    uint32_t size = is64bit ? 3 : 2;
    uint32_t scale = is64bit ? 8 : 4;
    assert((offset % scale) == 0);
    uint32_t imm12 = static_cast<uint32_t>(offset / scale) & 0xFFF;
    return (size << 30) | (0b111101 << 24) | (0b00 << 22) |
           (imm12 << 10) | RN(rn) | regNum(rt);
}

// Conversions

uint32_t Encoder::scvtf(FPR rd, GPR rn, bool fp64, bool int64) {
    uint32_t sf = int64 ? 1 : 0;
    uint32_t ftype = fp64 ? 1 : 0;
    return (sf << 31) | (0b00111100 << 23) | (ftype << 22) | (1 << 21) |
           (0b00010 << 16) | (0b000000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::ucvtf(FPR rd, GPR rn, bool fp64, bool int64) {
    uint32_t sf = int64 ? 1 : 0;
    uint32_t ftype = fp64 ? 1 : 0;
    return (sf << 31) | (0b00111100 << 23) | (ftype << 22) | (1 << 21) |
           (0b00011 << 16) | (0b000000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fcvtzs(GPR rd, FPR rn, bool int64, bool fp64) {
    uint32_t sf = int64 ? 1 : 0;
    uint32_t ftype = fp64 ? 1 : 0;
    return (sf << 31) | (0b00111100 << 23) | (ftype << 22) | (1 << 21) |
           (0b11000 << 16) | (0b000000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fcvtzu(GPR rd, FPR rn, bool int64, bool fp64) {
    uint32_t sf = int64 ? 1 : 0;
    uint32_t ftype = fp64 ? 1 : 0;
    return (sf << 31) | (0b00111100 << 23) | (ftype << 22) | (1 << 21) |
           (0b11001 << 16) | (0b000000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fcvtSD(FPR rd, FPR rn) {
    // FCVT Dd, Sn
    return (0b00011110 << 24) | (0 << 22) | (1 << 21) |
           (0b0001 << 17) | (0b01 << 15) | (0b10000 << 10) |
           (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::fcvtDS(FPR rd, FPR rn) {
    // FCVT Sd, Dn
    return (0b00011110 << 24) | (1 << 22) | (1 << 21) |
           (0b0001 << 17) | (0b00 << 15) | (0b10000 << 10) |
           (regNum(rn) << 5) | regNum(rd);
}

// Rounding

uint32_t Encoder::frintz(FPR rd, FPR rn, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (0b0001011 << 14) | (0b10000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::frintp(FPR rd, FPR rn, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (0b0001001 << 14) | (0b10000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::frintm(FPR rd, FPR rn, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (0b0001010 << 14) | (0b10000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

uint32_t Encoder::frintn(FPR rd, FPR rn, bool is64bit) {
    uint32_t ftype = is64bit ? 1 : 0;
    return (0b00011110 << 24) | (ftype << 22) | (1 << 21) |
           (0b0001000 << 14) | (0b10000 << 10) | (regNum(rn) << 5) | regNum(rd);
}

// NOP

uint32_t Encoder::nop() {
    return 0xD503201F;
}

// BRK

uint32_t Encoder::brk(uint16_t imm16) {
    return (0b11010100 << 24) | (0b001 << 21) | (static_cast<uint32_t>(imm16) << 5);
}

#undef SF
#undef RD
#undef RN
#undef RM
#undef RA

}  // namespace asmwasm::arm64
