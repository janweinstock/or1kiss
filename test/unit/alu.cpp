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
#include "testing.h"

using namespace testing;
using namespace or1kiss;

class alu : public Test
{
public:
    machine m;

    // runs a three register operation using r4 and r5 as inputs
    u32 run(u32 (*op)(u32, u32, u32), u32 a, u32 b) {
        m.gpr(3) = 0xdeadbeef;
        m.gpr(4) = a;
        m.gpr(5) = b;
        EXPECT_EQ(m.exec(op(3, 4, 5)), STEP_OK);
        return m.gpr(3);
    }

    // runs a two register operation using r4 as input
    u32 run(u32 (*op)(u32, u32), u32 a) {
        m.gpr(3) = 0xdeadbeef;
        m.gpr(4) = a;
        EXPECT_EQ(m.exec(op(3, 4)), STEP_OK);
        return m.gpr(3);
    }

    // runs an operation using r4 and an immediate as inputs
    template <typename IMM>
    u32 run_imm(u32 (*op)(u32, u32, IMM), u32 a, IMM imm) {
        m.gpr(3) = 0xdeadbeef;
        m.gpr(4) = a;
        EXPECT_EQ(m.exec(op(3, 4, imm)), STEP_OK);
        return m.gpr(3);
    }

    bool compare(insn::cond c, u32 a, u32 b) {
        m.gpr(4) = a;
        m.gpr(5) = b;
        EXPECT_EQ(m.exec(insn::sf(c, 4, 5)), STEP_OK);
        return m.flag();
    }

    bool compare_imm(insn::cond c, u32 a, s32 imm) {
        m.gpr(4) = a;
        EXPECT_EQ(m.exec(insn::sfi(c, 4, imm)), STEP_OK);
        return m.flag();
    }

    u64 mac() const { return (u64)m.spr(SPR_MACHI) << 32 | m.spr(SPR_MACLO); }

    void set_mac(u64 val) {
        m.set_spr(SPR_MACHI, val >> 32);
        m.set_spr(SPR_MACLO, val & 0xffffffff);
    }
};

TEST_F(alu, add) {
    EXPECT_EQ(run(insn::add, 1, 2), 3);
    EXPECT_FALSE(m.carry());
    EXPECT_FALSE(m.overflow());

    EXPECT_EQ(run(insn::add, 0xffffffff, 1), 0);
    EXPECT_TRUE(m.carry());
    EXPECT_FALSE(m.overflow());

    EXPECT_EQ(run(insn::add, 0x7fffffff, 1), 0x80000000);
    EXPECT_FALSE(m.carry());
    EXPECT_TRUE(m.overflow());

    EXPECT_EQ(run(insn::add, 0x80000000, 0x80000000), 0);
    EXPECT_TRUE(m.carry());
    EXPECT_TRUE(m.overflow());

    // flags must be cleared again
    EXPECT_EQ(run(insn::add, 0, 0), 0);
    EXPECT_FALSE(m.carry());
    EXPECT_FALSE(m.overflow());
}

TEST_F(alu, addi) {
    EXPECT_EQ(run_imm(insn::addi, 10, 5), 15);
    EXPECT_FALSE(m.carry());
    EXPECT_FALSE(m.overflow());

    EXPECT_EQ(run_imm(insn::addi, 10, -11), 0xffffffff);
    EXPECT_FALSE(m.carry());
    EXPECT_FALSE(m.overflow());

    EXPECT_EQ(run_imm(insn::addi, 10, -1), 9);
    EXPECT_TRUE(m.carry());
    EXPECT_FALSE(m.overflow());

    EXPECT_EQ(run_imm(insn::addi, 0x7fffffff, 0x7fff), 0x80007ffe);
    EXPECT_FALSE(m.carry());
    EXPECT_TRUE(m.overflow());

    EXPECT_EQ(run_imm(insn::addi, 0x80000000, -0x8000), 0x7fff8000);
    EXPECT_TRUE(m.carry());
    EXPECT_TRUE(m.overflow());
}

TEST_F(alu, addc) {
    EXPECT_EQ(run(insn::addc, 1, 2), 3);
    EXPECT_FALSE(m.carry());

    m.set_sr_bits(SR_CY);
    EXPECT_EQ(run(insn::addc, 1, 2), 4);
    EXPECT_FALSE(m.carry());
    EXPECT_FALSE(m.overflow());

    m.set_sr_bits(SR_CY);
    EXPECT_EQ(run(insn::addc, 0xffffffff, 0), 0);
    EXPECT_TRUE(m.carry());
    EXPECT_FALSE(m.overflow());

    // carry flag is still set from the previous operation
    EXPECT_EQ(run(insn::addc, 5, 0xffffffff), 5);
    EXPECT_TRUE(m.carry());
    EXPECT_FALSE(m.overflow());

    EXPECT_EQ(run(insn::addc, 0xffffffff, 0xffffffff), 0xffffffff);
    EXPECT_TRUE(m.carry());
    EXPECT_FALSE(m.overflow());

    EXPECT_EQ(run(insn::addc, 0x7fffffff, 0), 0x80000000);
    EXPECT_FALSE(m.carry());
    EXPECT_TRUE(m.overflow());

    // 64 bit addition: 0x00000001ffffffff + 0x0000000100000001
    EXPECT_EQ(run(insn::add, 0xffffffff, 0x00000001), 0);
    EXPECT_EQ(run(insn::addc, 0x00000001, 0x00000001), 3);
    EXPECT_FALSE(m.carry());
}

TEST_F(alu, addic) {
    EXPECT_EQ(run_imm(insn::addic, 7, 3), 10);
    m.set_sr_bits(SR_CY);
    EXPECT_EQ(run_imm(insn::addic, 7, 3), 11);
    EXPECT_FALSE(m.carry());
    m.set_sr_bits(SR_CY);
    EXPECT_EQ(run_imm(insn::addic, 7, -1), 7);
    EXPECT_TRUE(m.carry());
}

TEST_F(alu, sub) {
    EXPECT_EQ(run(insn::sub, 5, 3), 2);
    EXPECT_FALSE(m.carry());
    EXPECT_FALSE(m.overflow());

    EXPECT_EQ(run(insn::sub, 3, 5), 0xfffffffe);
    EXPECT_TRUE(m.carry());
    EXPECT_FALSE(m.overflow());

    EXPECT_EQ(run(insn::sub, 0x80000000, 1), 0x7fffffff);
    EXPECT_FALSE(m.carry());
    EXPECT_TRUE(m.overflow());

    EXPECT_EQ(run(insn::sub, 0x7fffffff, 0xffffffff), 0x80000000);
    EXPECT_TRUE(m.carry());
    EXPECT_TRUE(m.overflow());

    EXPECT_EQ(run(insn::sub, 0, 0), 0);
    EXPECT_FALSE(m.carry());
    EXPECT_FALSE(m.overflow());
}

TEST_F(alu, logic) {
    EXPECT_EQ(run(insn::land, 0xff00ff00, 0x0ff00ff0), 0x0f000f00);
    EXPECT_EQ(run(insn::lor, 0xff00ff00, 0x0ff00ff0), 0xfff0fff0);
    EXPECT_EQ(run(insn::lxor, 0xff00ff00, 0x0ff00ff0), 0xf0f0f0f0);

    // immediates of l.andi and l.ori are zero extended
    EXPECT_EQ(run_imm(insn::andi, 0xffffffff, 0xff00u), 0x0000ff00);
    EXPECT_EQ(run_imm(insn::ori, 0x12340000, 0xff00u), 0x1234ff00);

    // immediate of l.xori is sign extended
    EXPECT_EQ(run_imm(insn::xori, 0x12345678, -1), 0xedcba987);
    EXPECT_EQ(run_imm(insn::xori, 0x12345678, 0x00ff), 0x12345687);
}

TEST_F(alu, movhi) {
    EXPECT_EQ(m.exec(insn::movhi(3, 0x1234)), STEP_OK);
    EXPECT_EQ(m.gpr(3), 0x12340000);
    EXPECT_EQ(m.exec(insn::ori(3, 3, 0x5678)), STEP_OK);
    EXPECT_EQ(m.gpr(3), 0x12345678);
    EXPECT_EQ(m.exec(insn::movhi(3, 0xffff)), STEP_OK);
    EXPECT_EQ(m.gpr(3), 0xffff0000);
}

TEST_F(alu, zero_register) {
    m.gpr(4) = 5;
    EXPECT_EQ(m.exec(insn::addi(0, 4, 1)), STEP_OK);
    EXPECT_EQ(m.gpr(0), 0);
    EXPECT_EQ(m.exec(insn::movhi(0, 0xffff)), STEP_OK);
    EXPECT_EQ(m.gpr(0), 0);
    EXPECT_EQ(m.exec(insn::add(3, 0, 4)), STEP_OK);
    EXPECT_EQ(m.gpr(3), 5);
}

TEST_F(alu, shift) {
    EXPECT_EQ(run(insn::sll, 0x80000001, 1), 0x00000002);
    EXPECT_EQ(run(insn::sll, 0x00000001, 31), 0x80000000);
    EXPECT_EQ(run(insn::sll, 0x12345678, 0), 0x12345678);
    EXPECT_EQ(run(insn::sll, 0x12345678, 32 + 4), 0x23456780);

    EXPECT_EQ(run(insn::srl, 0x80000001, 1), 0x40000000);
    EXPECT_EQ(run(insn::srl, 0x80000000, 31), 0x00000001);
    EXPECT_EQ(run(insn::srl, 0x12345678, 0), 0x12345678);
    EXPECT_EQ(run(insn::srl, 0x12345678, 32 + 4), 0x01234567);

    EXPECT_EQ(run(insn::sra, 0x80000001, 1), 0xc0000000);
    EXPECT_EQ(run(insn::sra, 0x80000000, 31), 0xffffffff);
    EXPECT_EQ(run(insn::sra, 0x7fffffff, 31), 0x00000000);
    EXPECT_EQ(run(insn::sra, 0x12345678, 0), 0x12345678);
    EXPECT_EQ(run(insn::sra, 0x87654321, 0), 0x87654321);
    EXPECT_EQ(run(insn::sra, 0x87654321, 32 + 4), 0xf8765432);

    EXPECT_EQ(run_imm(insn::slli, 0x80000001, 1u), 0x00000002);
    EXPECT_EQ(run_imm(insn::slli, 0x00000001, 31u), 0x80000000);
    EXPECT_EQ(run_imm(insn::srli, 0x80000001, 1u), 0x40000000);
    EXPECT_EQ(run_imm(insn::srli, 0x80000000, 31u), 0x00000001);
    EXPECT_EQ(run_imm(insn::srai, 0x80000001, 1u), 0xc0000000);
    EXPECT_EQ(run_imm(insn::srai, 0x80000000, 31u), 0xffffffff);
    EXPECT_EQ(run_imm(insn::srai, 0x40000000, 30u), 0x00000001);
}

TEST_F(alu, rotate) {
    EXPECT_EQ(run(insn::ror, 0x12345678, 0), 0x12345678);
    EXPECT_EQ(run(insn::ror, 0x12345678, 4), 0x81234567);
    EXPECT_EQ(run(insn::ror, 0x12345678, 8), 0x78123456);
    EXPECT_EQ(run(insn::ror, 0x00000001, 1), 0x80000000);
    EXPECT_EQ(run(insn::ror, 0x80000000, 31), 0x00000001);
    EXPECT_EQ(run(insn::ror, 0x12345678, 32), 0x12345678);
    EXPECT_EQ(run(insn::ror, 0x12345678, 32 + 16), 0x56781234);

    EXPECT_EQ(run_imm(insn::rori, 0x12345678, 0u), 0x12345678);
    EXPECT_EQ(run_imm(insn::rori, 0x12345678, 4u), 0x81234567);
    EXPECT_EQ(run_imm(insn::rori, 0x12345678, 16u), 0x56781234);
    EXPECT_EQ(run_imm(insn::rori, 0x00000001, 1u), 0x80000000);
    EXPECT_EQ(run_imm(insn::rori, 0x80000000, 31u), 0x00000001);
}

TEST_F(alu, extend) {
    EXPECT_EQ(run(insn::extbs, 0x1234567f), 0x0000007f);
    EXPECT_EQ(run(insn::extbs, 0x12345680), 0xffffff80);
    EXPECT_EQ(run(insn::extbz, 0x12345680), 0x00000080);
    EXPECT_EQ(run(insn::exths, 0x12347fff), 0x00007fff);
    EXPECT_EQ(run(insn::exths, 0x12348000), 0xffff8000);
    EXPECT_EQ(run(insn::exthz, 0x12348000), 0x00008000);
    EXPECT_EQ(run(insn::extws, 0x87654321), 0x87654321);
    EXPECT_EQ(run(insn::extwz, 0x87654321), 0x87654321);
}

TEST_F(alu, cmov) {
    m.set_sr_bits(SR_F, true);
    EXPECT_EQ(run(insn::cmov, 11, 22), 11);
    m.set_sr_bits(SR_F, false);
    EXPECT_EQ(run(insn::cmov, 11, 22), 22);
}

TEST_F(alu, find_bits) {
    EXPECT_EQ(run(insn::ff1, 0x00000000), 0);
    EXPECT_EQ(run(insn::ff1, 0x00000001), 1);
    EXPECT_EQ(run(insn::ff1, 0x00000008), 4);
    EXPECT_EQ(run(insn::ff1, 0x80000000), 32);
    EXPECT_EQ(run(insn::ff1, 0xfffffff0), 5);

    EXPECT_EQ(run(insn::fl1, 0x00000000), 0);
    EXPECT_EQ(run(insn::fl1, 0x00000001), 1);
    EXPECT_EQ(run(insn::fl1, 0x00000008), 4);
    EXPECT_EQ(run(insn::fl1, 0x80000000), 32);
    EXPECT_EQ(run(insn::fl1, 0x0fffffff), 28);
}

TEST_F(alu, mul) {
    EXPECT_EQ(run(insn::mul, 6, 7), 42);
    EXPECT_FALSE(m.overflow());
    EXPECT_EQ(run(insn::mul, (u32)-2, 3), (u32)-6);
    EXPECT_FALSE(m.overflow());
    EXPECT_EQ(run(insn::mul, (u32)-2, (u32)-3), 6);
    EXPECT_FALSE(m.overflow());
    EXPECT_EQ(run(insn::mul, 0x10000, 0x10000), 0);
    EXPECT_TRUE(m.overflow());
    EXPECT_EQ(run(insn::mul, 0x40000000, 2), 0x80000000);
    EXPECT_TRUE(m.overflow());
    EXPECT_EQ(run(insn::mul, 0x80000000, 1), 0x80000000);
    EXPECT_FALSE(m.overflow());

    EXPECT_EQ(run_imm(insn::muli, 6, 7), 42);
    EXPECT_FALSE(m.overflow());
    EXPECT_EQ(run_imm(insn::muli, 6, -7), (u32)-42);
    EXPECT_FALSE(m.overflow());
    EXPECT_EQ(run_imm(insn::muli, 0x10000000, 0x7fff), 0xf0000000);
    EXPECT_TRUE(m.overflow());
}

TEST_F(alu, mulu) {
    EXPECT_EQ(run(insn::mulu, 6, 7), 42);
    EXPECT_FALSE(m.carry());
    EXPECT_EQ(run(insn::mulu, 0xffffffff, 1), 0xffffffff);
    EXPECT_FALSE(m.carry());
    EXPECT_EQ(run(insn::mulu, 0xffffffff, 2), 0xfffffffe);
    EXPECT_TRUE(m.carry());
    EXPECT_EQ(run(insn::mulu, 0x10000, 0x10000), 0);
    EXPECT_TRUE(m.carry());
    EXPECT_EQ(run(insn::mulu, 0, 0), 0);
    EXPECT_FALSE(m.carry());
}

TEST_F(alu, muld) {
    m.gpr(4) = (u32)-2;
    m.gpr(5) = 3;
    EXPECT_EQ(m.exec(insn::muld(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), (u64)-6);

    m.gpr(4) = 0x7fffffff;
    m.gpr(5) = 0x7fffffff;
    EXPECT_EQ(m.exec(insn::muld(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), 0x3fffffff00000001ull);
    EXPECT_FALSE(m.overflow());

    m.gpr(4) = 0xffffffff;
    m.gpr(5) = 0xffffffff;
    EXPECT_EQ(m.exec(insn::muldu(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), 0xfffffffe00000001ull);
    EXPECT_FALSE(m.carry());

    m.gpr(4) = 0xffffffff;
    m.gpr(5) = 0xffffffff;
    EXPECT_EQ(m.exec(insn::muld(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), 1);
}

TEST_F(alu, div) {
    EXPECT_EQ(run(insn::div, 42, 7), 6);
    EXPECT_FALSE(m.overflow());
    EXPECT_EQ(run(insn::div, 7, (u32)-2), (u32)-3);
    EXPECT_FALSE(m.overflow());
    EXPECT_EQ(run(insn::div, (u32)-7, 2), (u32)-3);
    EXPECT_FALSE(m.overflow());
    EXPECT_EQ(run(insn::div, (u32)-8, (u32)-2), 4);
    EXPECT_FALSE(m.overflow());

    // division by zero sets the overflow flag
    run(insn::div, 42, 0);
    EXPECT_TRUE(m.overflow());
    EXPECT_EQ(run(insn::div, 42, 1), 42);
    EXPECT_FALSE(m.overflow());

    // the one division that does not fit into 32 bits
    EXPECT_EQ(run(insn::div, 0x80000000, 0xffffffff), 0x80000000);
    EXPECT_TRUE(m.overflow());
}

TEST_F(alu, divu) {
    EXPECT_EQ(run(insn::divu, 42, 7), 6);
    EXPECT_FALSE(m.carry());
    EXPECT_EQ(run(insn::divu, 0xfffffffe, 2), 0x7fffffff);
    EXPECT_FALSE(m.carry());
    EXPECT_EQ(run(insn::divu, 0x80000000, 0xffffffff), 0);
    EXPECT_FALSE(m.carry());

    // division by zero sets the carry flag
    run(insn::divu, 42, 0);
    EXPECT_TRUE(m.carry());
    EXPECT_EQ(run(insn::divu, 42, 1), 42);
    EXPECT_FALSE(m.carry());
}

TEST_F(alu, compare) {
    const u32 neg = 0xfffffffe; // -2

    EXPECT_TRUE(compare(insn::EQ, 5, 5));
    EXPECT_FALSE(compare(insn::EQ, 5, 6));
    EXPECT_TRUE(compare(insn::NE, 5, 6));
    EXPECT_FALSE(compare(insn::NE, 5, 5));

    EXPECT_TRUE(compare(insn::GTU, neg, 5));
    EXPECT_FALSE(compare(insn::GTU, 5, neg));
    EXPECT_FALSE(compare(insn::GTU, 5, 5));
    EXPECT_TRUE(compare(insn::GEU, neg, 5));
    EXPECT_TRUE(compare(insn::GEU, 5, 5));
    EXPECT_FALSE(compare(insn::GEU, 5, neg));
    EXPECT_TRUE(compare(insn::LTU, 5, neg));
    EXPECT_FALSE(compare(insn::LTU, neg, 5));
    EXPECT_FALSE(compare(insn::LTU, 5, 5));
    EXPECT_TRUE(compare(insn::LEU, 5, neg));
    EXPECT_TRUE(compare(insn::LEU, 5, 5));
    EXPECT_FALSE(compare(insn::LEU, neg, 5));

    EXPECT_TRUE(compare(insn::GTS, 5, neg));
    EXPECT_FALSE(compare(insn::GTS, neg, 5));
    EXPECT_FALSE(compare(insn::GTS, 5, 5));
    EXPECT_TRUE(compare(insn::GES, 5, neg));
    EXPECT_TRUE(compare(insn::GES, 5, 5));
    EXPECT_FALSE(compare(insn::GES, neg, 5));
    EXPECT_TRUE(compare(insn::LTS, neg, 5));
    EXPECT_FALSE(compare(insn::LTS, 5, neg));
    EXPECT_FALSE(compare(insn::LTS, 5, 5));
    EXPECT_TRUE(compare(insn::LES, neg, 5));
    EXPECT_TRUE(compare(insn::LES, 5, 5));
    EXPECT_FALSE(compare(insn::LES, 5, neg));
}

TEST_F(alu, compare_immediate) {
    const u32 neg = 0xfffffffe; // -2

    EXPECT_TRUE(compare_imm(insn::EQ, 5, 5));
    EXPECT_FALSE(compare_imm(insn::EQ, 5, 6));
    EXPECT_TRUE(compare_imm(insn::EQ, neg, -2));
    EXPECT_TRUE(compare_imm(insn::NE, 5, 6));
    EXPECT_FALSE(compare_imm(insn::NE, neg, -2));

    // immediates are sign extended, even for unsigned comparisons
    EXPECT_TRUE(compare_imm(insn::GTU, neg, 5));
    EXPECT_FALSE(compare_imm(insn::GTU, 5, -2));
    EXPECT_TRUE(compare_imm(insn::GEU, neg, -2));
    EXPECT_FALSE(compare_imm(insn::GEU, 5, -2));
    EXPECT_TRUE(compare_imm(insn::LTU, 5, -2));
    EXPECT_FALSE(compare_imm(insn::LTU, neg, 5));
    EXPECT_TRUE(compare_imm(insn::LEU, neg, -2));
    EXPECT_FALSE(compare_imm(insn::LEU, neg, 5));

    EXPECT_TRUE(compare_imm(insn::GTS, 5, -2));
    EXPECT_FALSE(compare_imm(insn::GTS, neg, 5));
    EXPECT_TRUE(compare_imm(insn::GES, neg, -2));
    EXPECT_FALSE(compare_imm(insn::GES, neg, 5));
    EXPECT_TRUE(compare_imm(insn::LTS, neg, 5));
    EXPECT_FALSE(compare_imm(insn::LTS, 5, -2));
    EXPECT_TRUE(compare_imm(insn::LES, neg, -2));
    EXPECT_FALSE(compare_imm(insn::LES, 5, -2));
}

TEST_F(alu, mac) {
    m.gpr(4) = 3;
    m.gpr(5) = (u32)-4;
    EXPECT_EQ(m.exec(insn::mac(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), (u64)-12);
    EXPECT_EQ(m.exec(insn::mac(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), (u64)-24);

    EXPECT_EQ(m.exec(insn::msb(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), (u64)-12);

    EXPECT_EQ(m.exec(insn::maci(4, 10)), STEP_OK);
    EXPECT_EQ(mac(), 18);
    EXPECT_EQ(m.exec(insn::maci(4, -10)), STEP_OK);
    EXPECT_EQ(mac(), (u64)-12);

    // overflow refers to the 64 bit accumulator
    EXPECT_FALSE(m.overflow());
    set_mac(0x7fffffffffffffffull);
    EXPECT_EQ(m.exec(insn::maci(4, 1)), STEP_OK);
    EXPECT_EQ(mac(), 0x8000000000000002ull);
    EXPECT_TRUE(m.overflow());
    EXPECT_EQ(m.exec(insn::msb(4, 4)), STEP_OK);
    EXPECT_EQ(mac(), 0x7ffffffffffffff9ull);
    EXPECT_TRUE(m.overflow());
    set_mac((u64)-12);
    EXPECT_EQ(m.exec(insn::maci(4, 0)), STEP_OK);
    EXPECT_FALSE(m.overflow());

    // l.macrc reads the lower half and clears the accumulator
    EXPECT_EQ(m.exec(insn::macrc(3)), STEP_OK);
    EXPECT_EQ(m.gpr(3), (u32)-12);
    EXPECT_EQ(mac(), 0);
}

TEST_F(alu, macu) {
    m.gpr(4) = 0xffffffff;
    m.gpr(5) = 2;
    EXPECT_EQ(m.exec(insn::macu(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), 0x1fffffffeull);
    EXPECT_FALSE(m.carry());
    EXPECT_EQ(m.exec(insn::macu(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), 0x3fffffffcull);
    EXPECT_FALSE(m.carry());
    EXPECT_EQ(m.exec(insn::msbu(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), 0x1fffffffeull);
    EXPECT_FALSE(m.carry());

    // 64 bit borrow of the accumulator
    set_mac(1);
    EXPECT_EQ(m.exec(insn::msbu(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), 0xfffffffe00000003ull);
    EXPECT_TRUE(m.carry());

    // 64 bit carry out of the accumulator
    set_mac(0xffffffffffffffffull);
    m.gpr(4) = 1;
    m.gpr(5) = 1;
    EXPECT_EQ(m.exec(insn::macu(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), 0);
    EXPECT_TRUE(m.carry());
    EXPECT_EQ(m.exec(insn::macu(4, 5)), STEP_OK);
    EXPECT_EQ(mac(), 1);
    EXPECT_FALSE(m.carry());
}

TEST_F(alu, macrc_registers) {
    // every register must be usable as destination of l.macrc
    for (u32 reg = 1; reg < 32; reg++) {
        set_mac(0x100 + reg);
        EXPECT_EQ(m.exec(insn::macrc(reg)), STEP_OK);
        EXPECT_EQ(m.gpr(reg), 0x100 + reg) << "r" << reg;
    }
}

TEST_F(alu, range_exception) {
    // arithmetic exceptions are only taken when enabled in SR and AECR
    m.set_spr(SPR_AECR, AE_OVADDE | AE_DBZE);
    EXPECT_EQ(run(insn::add, 0x7fffffff, 1), 0x80000000);
    EXPECT_EQ(m.pc(), machine::RESET_VECTOR + 4);

    m.set_sr_bits(SR_OVE);
    m.set_spr(SPR_AECR, 0);
    EXPECT_EQ(run(insn::add, 0x7fffffff, 1), 0x80000000);
    EXPECT_EQ(m.pc(), machine::RESET_VECTOR + 8);

    m.set_spr(SPR_AECR, AE_OVADDE | AE_DBZE);
    u32 pc = m.pc();
    EXPECT_EQ(run(insn::add, 0x7fffffff, 1), 0x80000000);
    EXPECT_EQ(m.pc(), 0xb00);
    EXPECT_EQ(m.spr(SPR_EPCR), pc);
    EXPECT_EQ(m.spr(SPR_AESR), AE_OVADDE);
    EXPECT_TRUE(m.spr(SPR_ESR) & SR_OVE);

    m.set_spr(SPR_AESR, 0);
    m.set_sr_bits(SR_OVE);
    pc = m.pc();
    run(insn::div, 1, 0);
    EXPECT_EQ(m.pc(), 0xb00);
    EXPECT_EQ(m.spr(SPR_EPCR), pc);
    EXPECT_EQ(m.spr(SPR_AESR), AE_DBZE);
}
