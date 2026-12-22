/******************************************************************************
 *                                                                            *
 * Copyright 2026 Jan Henrik Weinstock                                        *
 *                                                                            *
 * Licensed under the Apache License, Version 2.0 (the "License");            *
 * you may not use this file except in compliance with the License.           *
 * You may obtain a copy of the License at                                    *
 *                                                                            *
 *     http://www.apache.org/licenses/LICENSE-2.0                             *
 *                                                                            *
 * Unless required by applicable law or agreed to in writing, software        *
 * distributed under the License is distributed on an "AS IS" BASIS,          *
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.   *
 * See the License for the specific language governing permissions and        *
 * limitations under the License.                                             *
 *                                                                            *
 ******************************************************************************/

#ifndef OR1KISS_TESTING_H
#define OR1KISS_TESTING_H

#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include "or1kiss.h"

namespace testing {

using or1kiss::u8;
using or1kiss::u16;
using or1kiss::u32;
using or1kiss::u64;
using or1kiss::s16;
using or1kiss::s32;
using or1kiss::s64;

// Minimal instruction encoders, so that tests can be written without a
// cross-assembler. Naming follows the mnemonics from the architecture manual.
namespace insn {

constexpr u32 rdab(u32 op, u32 d, u32 a, u32 b, u32 fn = 0) {
    return op << 26 | d << 21 | a << 16 | b << 11 | fn;
}

constexpr u32 rdai(u32 op, u32 d, u32 a, u32 imm) {
    return op << 26 | d << 21 | a << 16 | (imm & 0xffff);
}

constexpr u32 rabi(u32 op, u32 a, u32 b, u32 imm) {
    return op << 26 | ((imm >> 11) & 0x1f) << 21 | a << 16 | b << 11 |
           (imm & 0x7ff);
}

constexpr u32 jump(u32 op, s32 n) {
    return op << 26 | (static_cast<u32>(n) & 0x3ffffff);
}

// control flow, offsets are given in instructions relative to the jump
constexpr u32 j(s32 n) {
    return jump(0x00, n);
}

constexpr u32 jal(s32 n) {
    return jump(0x01, n);
}

constexpr u32 bnf(s32 n) {
    return jump(0x03, n);
}

constexpr u32 bf(s32 n) {
    return jump(0x04, n);
}

constexpr u32 jr(u32 b) {
    return rdab(0x11, 0, 0, b);
}

constexpr u32 jalr(u32 b) {
    return rdab(0x12, 0, 0, b);
}

// system
constexpr u32 nop(u32 k = 0) {
    return 0x15000000 | (k & 0xffff);
}

constexpr u32 sys(u32 k = 0) {
    return 0x20000000 | (k & 0xffff);
}

constexpr u32 trap(u32 k = 0) {
    return 0x21000000 | (k & 0xffff);
}

constexpr u32 rfe() {
    return 0x24000000;
}

constexpr u32 mfspr(u32 d, u32 a, u32 k) {
    return rdai(0x2d, d, a, k);
}

constexpr u32 mtspr(u32 a, u32 b, u32 k) {
    return rabi(0x30, a, b, k);
}

// load and store
constexpr u32 movhi(u32 d, u32 k) {
    return rdai(0x06, d, 0, k);
}

constexpr u32 lwa(u32 d, u32 a, s32 i) {
    return rdai(0x1b, d, a, i);
}

constexpr u32 lwz(u32 d, u32 a, s32 i) {
    return rdai(0x21, d, a, i);
}

constexpr u32 lws(u32 d, u32 a, s32 i) {
    return rdai(0x22, d, a, i);
}

constexpr u32 lbz(u32 d, u32 a, s32 i) {
    return rdai(0x23, d, a, i);
}

constexpr u32 lbs(u32 d, u32 a, s32 i) {
    return rdai(0x24, d, a, i);
}

constexpr u32 lhz(u32 d, u32 a, s32 i) {
    return rdai(0x25, d, a, i);
}

constexpr u32 lhs(u32 d, u32 a, s32 i) {
    return rdai(0x26, d, a, i);
}

constexpr u32 swa(u32 a, u32 b, s32 i) {
    return rabi(0x33, a, b, i);
}

constexpr u32 sw(u32 a, u32 b, s32 i) {
    return rabi(0x35, a, b, i);
}

constexpr u32 sb(u32 a, u32 b, s32 i) {
    return rabi(0x36, a, b, i);
}

constexpr u32 sh(u32 a, u32 b, s32 i) {
    return rabi(0x37, a, b, i);
}

// arithmetic and logic with immediates
constexpr u32 addi(u32 d, u32 a, s32 i) {
    return rdai(0x27, d, a, i);
}

constexpr u32 addic(u32 d, u32 a, s32 i) {
    return rdai(0x28, d, a, i);
}

constexpr u32 andi(u32 d, u32 a, u32 k) {
    return rdai(0x29, d, a, k);
}

constexpr u32 ori(u32 d, u32 a, u32 k) {
    return rdai(0x2a, d, a, k);
}

constexpr u32 xori(u32 d, u32 a, s32 i) {
    return rdai(0x2b, d, a, i);
}

constexpr u32 muli(u32 d, u32 a, s32 i) {
    return rdai(0x2c, d, a, i);
}

constexpr u32 slli(u32 d, u32 a, u32 l) {
    return rdai(0x2e, d, a, 0x00 | (l & 0x3f));
}

constexpr u32 srli(u32 d, u32 a, u32 l) {
    return rdai(0x2e, d, a, 0x40 | (l & 0x3f));
}

constexpr u32 srai(u32 d, u32 a, u32 l) {
    return rdai(0x2e, d, a, 0x80 | (l & 0x3f));
}

constexpr u32 rori(u32 d, u32 a, u32 l) {
    return rdai(0x2e, d, a, 0xc0 | (l & 0x3f));
}

// arithmetic and logic with registers
constexpr u32 add(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x000);
}

constexpr u32 addc(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x001);
}

constexpr u32 sub(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x002);
}

// and, or and xor are reserved words in c++
constexpr u32 and_(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x003);
}

constexpr u32 or_(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x004);
}

constexpr u32 xor_(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x005);
}

constexpr u32 mul(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x306);
}

constexpr u32 muld(u32 a, u32 b) {
    return rdab(0x38, 0, a, b, 0x307);
}

constexpr u32 sll(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x008);
}

constexpr u32 srl(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x048);
}

constexpr u32 sra(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x088);
}

constexpr u32 ror(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x0c8);
}

constexpr u32 div(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x309);
}

constexpr u32 divu(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x30a);
}

constexpr u32 mulu(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x30b);
}

constexpr u32 muldu(u32 a, u32 b) {
    return rdab(0x38, 0, a, b, 0x30d);
}

constexpr u32 exths(u32 d, u32 a) {
    return rdab(0x38, d, a, 0, 0x00c);
}

constexpr u32 extbs(u32 d, u32 a) {
    return rdab(0x38, d, a, 0, 0x04c);
}

constexpr u32 exthz(u32 d, u32 a) {
    return rdab(0x38, d, a, 0, 0x08c);
}

constexpr u32 extbz(u32 d, u32 a) {
    return rdab(0x38, d, a, 0, 0x0cc);
}

constexpr u32 extws(u32 d, u32 a) {
    return rdab(0x38, d, a, 0, 0x00d);
}

constexpr u32 extwz(u32 d, u32 a) {
    return rdab(0x38, d, a, 0, 0x04d);
}

constexpr u32 cmov(u32 d, u32 a, u32 b) {
    return rdab(0x38, d, a, b, 0x00e);
}

constexpr u32 ff1(u32 d, u32 a) {
    return rdab(0x38, d, a, 0, 0x00f);
}

constexpr u32 fl1(u32 d, u32 a) {
    return rdab(0x38, d, a, 0, 0x10f);
}

// comparisons
enum cond : u32 {
    EQ = 0x0,
    NE = 0x1,
    GTU = 0x2,
    GEU = 0x3,
    LTU = 0x4,
    LEU = 0x5,
    GTS = 0xa,
    GES = 0xb,
    LTS = 0xc,
    LES = 0xd,
};

constexpr u32 sf(cond c, u32 a, u32 b) {
    return rdab(0x39, c, a, b);
}

constexpr u32 sfi(cond c, u32 a, s32 i) {
    return rdai(0x2f, c, a, i);
}

// multiply and accumulate
constexpr u32 maci(u32 a, s32 i) {
    return rdai(0x13, 0, a, i);
}

constexpr u32 mac(u32 a, u32 b) {
    return rdab(0x31, 0, a, b, 0x1);
}

constexpr u32 msb(u32 a, u32 b) {
    return rdab(0x31, 0, a, b, 0x2);
}

constexpr u32 macu(u32 a, u32 b) {
    return rdab(0x31, 0, a, b, 0x3);
}

constexpr u32 msbu(u32 a, u32 b) {
    return rdab(0x31, 0, a, b, 0x4);
}

constexpr u32 macrc(u32 d) {
    return rdai(0x06, d, 0, 0x10000) | 0x10000;
}

// floating point
enum fpop : u32 {
    FADD = 0x0,
    FSUB = 0x1,
    FMUL = 0x2,
    FDIV = 0x3,
    FITOF = 0x4,
    FFTOI = 0x5,
    FREM = 0x6,
    FMADD = 0x7,
    FSFEQ = 0x8,
    FSFNE = 0x9,
    FSFGT = 0xa,
    FSFGE = 0xb,
    FSFLT = 0xc,
    FSFLE = 0xd,
};

constexpr u32 lfs(fpop op, u32 d, u32 a, u32 b) {
    return rdab(0x32, d, a, b, op);
}

// double precision operands are register pairs, bits 2..0 of pairs select
// the distance between the registers of the d, a and b pair, respectively
constexpr u32 lfd(fpop op, u32 d, u32 a, u32 b, u32 pairs = 0) {
    return rdab(0x32, d, a, b, (pairs & 7) << 8 | 0x10 | op);
}

} // namespace insn

// Simple big endian memory for the processor to run in. Accesses outside
// of the memory range are reported back as bus errors.
class test_env : public or1kiss::env
{
private:
    std::vector<u8> m_mem;
    bool m_dmi;

public:
    u64 num_transactions;

    test_env(size_t size = 0x10000, bool dmi = true):
        or1kiss::env(or1kiss::ENDIAN_BIG),
        m_mem(size),
        m_dmi(dmi),
        num_transactions(0) {
        if (m_dmi) {
            set_data_ptr(m_mem.data(), 0, size - 1, 0);
            set_insn_ptr(m_mem.data(), 0, size - 1, 0);
        }
    }

    virtual ~test_env() = default;

    size_t size() const { return m_mem.size(); }
    u8* data() { return m_mem.data(); }

    virtual or1kiss::response transact(const or1kiss::request& req) override {
        num_transactions++;
        if ((u64)req.addr + req.size > m_mem.size())
            return or1kiss::RESP_ERROR;
        if (req.is_write())
            memcpy(m_mem.data() + req.addr, req.data, req.size);
        else
            memcpy(req.data, m_mem.data() + req.addr, req.size);
        return or1kiss::RESP_SUCCESS;
    }

    u8 read8(u32 addr) const { return m_mem.at(addr); }

    u16 read16(u32 addr) const { return read8(addr) << 8 | read8(addr + 1); }

    u32 read32(u32 addr) const {
        return (u32)read16(addr) << 16 | read16(addr + 2);
    }

    void write8(u32 addr, u8 val) { m_mem.at(addr) = val; }

    void write16(u32 addr, u16 val) {
        write8(addr, val >> 8);
        write8(addr + 1, val & 0xff);
    }

    void write32(u32 addr, u32 val) {
        write16(addr, val >> 16);
        write16(addr + 2, val & 0xffff);
    }

    void load(u32 addr, const std::vector<u32>& program) {
        for (u32 word : program) {
            write32(addr, word);
            addr += 4;
        }
    }
};

// Processor and memory bundled together; programs get placed at the reset
// vector and are single stepped by the tests.
class machine
{
public:
    enum : u32 { RESET_VECTOR = 0x100 };

    test_env env;
    or1kiss::or1k cpu;

    machine(size_t memsize = 0x10000, bool dmi = true,
            or1kiss::decode_cache_size dcsz = or1kiss::DECODE_CACHE_SIZE_1K):
        env(memsize, dmi), cpu(&env, dcsz) {
        cpu.allow_sleep(false);
    }

    // drops instructions that have already been decoded from the cache
    void invalidate(u32 addr, u32 size = 4) {
        for (u32 off = 0; off < size; off += 32)
            cpu.set_spr(or1kiss::SPR_ICBIR, addr + off, true);
    }

    void load(const std::vector<u32>& program, u32 addr = RESET_VECTOR) {
        env.load(addr, program);
        invalidate(addr, program.size() * 4);
    }

    or1kiss::step_result step(unsigned int n = 1) {
        or1kiss::step_result result = or1kiss::STEP_OK;
        for (unsigned int i = 0; i < n && result == or1kiss::STEP_OK; i++) {
            unsigned int cycles = 1;
            result = cpu.step(cycles);
        }

        return result;
    }

    // executes a single instruction with the processor in its current state
    or1kiss::step_result exec(u32 insn) {
        env.write32(pc(), insn);
        invalidate(pc());
        return step();
    }

    u32& gpr(int i) { return cpu.gpr[i]; }
    u32 pc() const { return cpu.get_spr(or1kiss::SPR_NPC, true); }
    u32 sr() const { return cpu.get_spr(or1kiss::SPR_SR, true); }
    u32 spr(u32 reg) const { return cpu.get_spr(reg, true); }
    void set_spr(u32 reg, u32 val) { cpu.set_spr(reg, val, true); }

    bool flag() const { return sr() & or1kiss::SR_F; }
    bool carry() const { return sr() & or1kiss::SR_CY; }
    bool overflow() const { return sr() & or1kiss::SR_OV; }

    void set_sr_bits(u32 bits, bool set = true) {
        set_spr(or1kiss::SPR_SR, set ? sr() | bits : sr() & ~bits);
    }
};

} // namespace testing

#endif
