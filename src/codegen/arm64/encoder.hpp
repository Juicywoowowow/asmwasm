#pragma once

#include "codegen/arm64/registers.hpp"
#include <cstdint>

namespace asmwasm::arm64 {

// ARM64 instruction encoder
// All ARM64 instructions are 32 bits (4 bytes)
class Encoder {
public:
    // Data processing - immediate

    // ADD Xd, Xn, #imm12 (or Wd, Wn)
    static uint32_t addImm(GPR rd, GPR rn, uint32_t imm12, bool is64bit = true);

    // SUB Xd, Xn, #imm12
    static uint32_t subImm(GPR rd, GPR rn, uint32_t imm12, bool is64bit = true);

    // CMP Xn, #imm12 (SUBS XZR, Xn, #imm12)
    static uint32_t cmpImm(GPR rn, uint32_t imm12, bool is64bit = true);

    // AND Xd, Xn, #imm (bitmask immediate)
    static uint32_t andImm(GPR rd, GPR rn, uint64_t imm, bool is64bit = true);

    // ORR Xd, Xn, #imm (bitmask immediate)
    static uint32_t orrImm(GPR rd, GPR rn, uint64_t imm, bool is64bit = true);

    // Data processing - register

    // ADD Xd, Xn, Xm
    static uint32_t addReg(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // SUB Xd, Xn, Xm
    static uint32_t subReg(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // MUL Xd, Xn, Xm (MADD Xd, Xn, Xm, XZR)
    static uint32_t mul(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // SDIV Xd, Xn, Xm
    static uint32_t sdiv(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // UDIV Xd, Xn, Xm
    static uint32_t udiv(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // MSUB Xd, Xn, Xm, Xa (Xd = Xa - Xn*Xm, for remainder)
    static uint32_t msub(GPR rd, GPR rn, GPR rm, GPR ra, bool is64bit = true);

    // Logical operations

    // AND Xd, Xn, Xm
    static uint32_t andReg(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // ORR Xd, Xn, Xm
    static uint32_t orrReg(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // EOR Xd, Xn, Xm
    static uint32_t eorReg(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // Shifts

    // LSL Xd, Xn, Xm (LSLV)
    static uint32_t lslReg(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // LSR Xd, Xn, Xm (LSRV)
    static uint32_t lsrReg(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // ASR Xd, Xn, Xm (ASRV)
    static uint32_t asrReg(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // ROR Xd, Xn, Xm (RORV)
    static uint32_t rorReg(GPR rd, GPR rn, GPR rm, bool is64bit = true);

    // Bit manipulation

    // CLZ Xd, Xn
    static uint32_t clz(GPR rd, GPR rn, bool is64bit = true);

    // CTZ is done via RBIT + CLZ

    // RBIT Xd, Xn
    static uint32_t rbit(GPR rd, GPR rn, bool is64bit = true);

    // Load/Store

    // LDR Xt, [Xn, #offset] (scaled offset)
    static uint32_t ldrOffset(GPR rt, GPR rn, int32_t offset, bool is64bit = true);

    // LDR Xt, [Xn, Xm] (register offset)
    static uint32_t ldrReg(GPR rt, GPR rn, GPR rm, bool is64bit = true);

    // LDRSW Xt, [Xn, #offset] (sign-extend word)
    static uint32_t ldrswOffset(GPR rt, GPR rn, int32_t offset);

    // LDRH Wt, [Xn, #offset] (half-word)
    static uint32_t ldrhOffset(GPR rt, GPR rn, int32_t offset);

    // LDRSH Wt, [Xn, #offset] (signed half-word to 32-bit)
    static uint32_t ldrshOffset32(GPR rt, GPR rn, int32_t offset);

    // LDRB Wt, [Xn, #offset]
    static uint32_t ldrbOffset(GPR rt, GPR rn, int32_t offset);

    // LDRSB Wt, [Xn, #offset] (signed byte to 32-bit)
    static uint32_t ldrsbOffset32(GPR rt, GPR rn, int32_t offset);

    // STR Xt, [Xn, #offset]
    static uint32_t strOffset(GPR rt, GPR rn, int32_t offset, bool is64bit = true);

    // STR Xt, [Xn, Xm]
    static uint32_t strReg(GPR rt, GPR rn, GPR rm, bool is64bit = true);

    // STRH Wt, [Xn, #offset]
    static uint32_t strhOffset(GPR rt, GPR rn, int32_t offset);

    // STRB Wt, [Xn, #offset]
    static uint32_t strbOffset(GPR rt, GPR rn, int32_t offset);

    // Load/Store pair

    // STP Xt1, Xt2, [Xn, #offset]!  (pre-index)
    static uint32_t stpPre(GPR rt1, GPR rt2, GPR rn, int32_t offset);

    // LDP Xt1, Xt2, [Xn], #offset  (post-index)
    static uint32_t ldpPost(GPR rt1, GPR rt2, GPR rn, int32_t offset);

    // Branches

    // B offset (unconditional)
    static uint32_t b(int32_t offset_bytes);

    // BL offset (branch with link)
    static uint32_t bl(int32_t offset_bytes);

    // B.cond offset (conditional)
    static uint32_t bCond(Cond cond, int32_t offset_bytes);

    // CBZ Xt, offset
    static uint32_t cbz(GPR rt, int32_t offset_bytes, bool is64bit = true);

    // CBNZ Xt, offset
    static uint32_t cbnz(GPR rt, int32_t offset_bytes, bool is64bit = true);

    // BR Xn (branch to register)
    static uint32_t br(GPR rn);

    // BLR Xn (branch with link to register)
    static uint32_t blr(GPR rn);

    // RET (Xn) (defaults to X30)
    static uint32_t ret(GPR rn = GPR::X30);

    // Move

    // MOV Xd, Xm (ORR Xd, XZR, Xm)
    static uint32_t movReg(GPR rd, GPR rm, bool is64bit = true);

    // MOVZ Xd, #imm16, LSL #shift
    static uint32_t movz(GPR rd, uint16_t imm16, uint8_t shift = 0, bool is64bit = true);

    // MOVK Xd, #imm16, LSL #shift
    static uint32_t movk(GPR rd, uint16_t imm16, uint8_t shift = 0, bool is64bit = true);

    // MOVN Xd, #imm16, LSL #shift
    static uint32_t movn(GPR rd, uint16_t imm16, uint8_t shift = 0, bool is64bit = true);

    // Comparison

    // CMP Xn, Xm (SUBS XZR, Xn, Xm)
    static uint32_t cmpReg(GPR rn, GPR rm, bool is64bit = true);

    // TST Xn, Xm (ANDS XZR, Xn, Xm)
    static uint32_t tstReg(GPR rn, GPR rm, bool is64bit = true);

    // Conditional select

    // CSEL Xd, Xn, Xm, cond
    static uint32_t csel(GPR rd, GPR rn, GPR rm, Cond cond, bool is64bit = true);

    // CSET Xd, cond (CSINC Xd, XZR, XZR, !cond)
    static uint32_t cset(GPR rd, Cond cond, bool is64bit = true);

    // Extensions

    // SXTB Xd, Wn (sign-extend byte)
    static uint32_t sxtb(GPR rd, GPR rn, bool is64bit = true);

    // SXTH Xd, Wn (sign-extend halfword)
    static uint32_t sxth(GPR rd, GPR rn, bool is64bit = true);

    // SXTW Xd, Wn (sign-extend word)
    static uint32_t sxtw(GPR rd, GPR rn);

    // UXTB Wd, Wn (zero-extend byte) - just AND
    static uint32_t uxtb(GPR rd, GPR rn);

    // UXTH Wd, Wn (zero-extend halfword) - just AND
    static uint32_t uxth(GPR rd, GPR rn);

    // Floating-point operations

    // FADD Vd, Vn, Vm
    static uint32_t fadd(FPR rd, FPR rn, FPR rm, bool is64bit);

    // FSUB Vd, Vn, Vm
    static uint32_t fsub(FPR rd, FPR rn, FPR rm, bool is64bit);

    // FMUL Vd, Vn, Vm
    static uint32_t fmul(FPR rd, FPR rn, FPR rm, bool is64bit);

    // FDIV Vd, Vn, Vm
    static uint32_t fdiv(FPR rd, FPR rn, FPR rm, bool is64bit);

    // FABS Vd, Vn
    static uint32_t fabs(FPR rd, FPR rn, bool is64bit);

    // FNEG Vd, Vn
    static uint32_t fneg(FPR rd, FPR rn, bool is64bit);

    // FSQRT Vd, Vn
    static uint32_t fsqrt(FPR rd, FPR rn, bool is64bit);

    // FMIN Vd, Vn, Vm
    static uint32_t fmin(FPR rd, FPR rn, FPR rm, bool is64bit);

    // FMAX Vd, Vn, Vm
    static uint32_t fmax(FPR rd, FPR rn, FPR rm, bool is64bit);

    // FCMP Vn, Vm
    static uint32_t fcmp(FPR rn, FPR rm, bool is64bit);

    // FMOV Vd, Vn
    static uint32_t fmovReg(FPR rd, FPR rn, bool is64bit);

    // FMOV Xd, Vn (FP to GP)
    static uint32_t fmovToGP(GPR rd, FPR rn, bool is64bit);

    // FMOV Vd, Xn (GP to FP)
    static uint32_t fmovFromGP(FPR rd, GPR rn, bool is64bit);

    // FP Load/Store

    // LDR Dt, [Xn, #offset]
    static uint32_t fldrOffset(FPR rt, GPR rn, int32_t offset, bool is64bit);

    // STR Dt, [Xn, #offset]
    static uint32_t fstrOffset(FPR rt, GPR rn, int32_t offset, bool is64bit);

    // Conversions

    // SCVTF Vd, Xn (signed int to float)
    static uint32_t scvtf(FPR rd, GPR rn, bool fp64, bool int64);

    // UCVTF Vd, Xn (unsigned int to float)
    static uint32_t ucvtf(FPR rd, GPR rn, bool fp64, bool int64);

    // FCVTZS Xd, Vn (float to signed int, round toward zero)
    static uint32_t fcvtzs(GPR rd, FPR rn, bool int64, bool fp64);

    // FCVTZU Xd, Vn (float to unsigned int, round toward zero)
    static uint32_t fcvtzu(GPR rd, FPR rn, bool int64, bool fp64);

    // FCVT Dd, Sn (single to double)
    static uint32_t fcvtSD(FPR rd, FPR rn);

    // FCVT Sd, Dn (double to single)
    static uint32_t fcvtDS(FPR rd, FPR rn);

    // Rounding

    // FRINTZ Vd, Vn (round toward zero / truncate)
    static uint32_t frintz(FPR rd, FPR rn, bool is64bit);

    // FRINTP Vd, Vn (round toward +inf / ceil)
    static uint32_t frintp(FPR rd, FPR rn, bool is64bit);

    // FRINTM Vd, Vn (round toward -inf / floor)
    static uint32_t frintm(FPR rd, FPR rn, bool is64bit);

    // FRINTN Vd, Vn (round to nearest, ties to even)
    static uint32_t frintn(FPR rd, FPR rn, bool is64bit);

    // Copysign - use FNEG + FABS + BIT manipulation
    // (Complex, handled by emitter)

    // NOP
    static uint32_t nop();

    // BRK #imm16 (breakpoint for debugging/traps)
    static uint32_t brk(uint16_t imm16 = 0);
};

}  // namespace asmwasm::arm64
