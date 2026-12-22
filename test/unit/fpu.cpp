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

#include <cmath>
#include <limits>

using namespace testing;
using namespace or1kiss;

enum : u32 { VEC_FP = 0xd00 };

static u32 f2u(float f) {
    u32 u;
    memcpy(&u, &f, sizeof(u));
    return u;
}

static float u2f(u32 u) {
    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static u64 d2u(double d) {
    u64 u;
    memcpy(&u, &d, sizeof(u));
    return u;
}

static double u2d(u64 u) {
    double d;
    memcpy(&d, &u, sizeof(d));
    return d;
}

class fpu : public Test
{
public:
    machine m;

    const float inf32 = std::numeric_limits<float>::infinity();
    const float nan32 = std::numeric_limits<float>::quiet_NaN();
    const float max32 = std::numeric_limits<float>::max();
    const float min32 = std::numeric_limits<float>::min();

    const double inf64 = std::numeric_limits<double>::infinity();
    const double nan64 = std::numeric_limits<double>::quiet_NaN();
    const double max64 = std::numeric_limits<double>::max();

    u32 fpcsr() { return m.spr(SPR_FPCSR); }
    u32 flags() { return fpcsr() & ~0x7u; }

    // single precision: r3 = r4 <op> r5
    float run(insn::fpop op, float a, float b = 0.0f) {
        m.gpr(4) = f2u(a);
        m.gpr(5) = f2u(b);
        EXPECT_EQ(m.exec(insn::lfs(op, 3, 4, 5)), STEP_OK);
        return u2f(m.gpr(3));
    }

    bool compare(insn::fpop op, float a, float b) {
        m.gpr(4) = f2u(a);
        m.gpr(5) = f2u(b);
        EXPECT_EQ(m.exec(insn::lfs(op, 0, 4, 5)), STEP_OK);
        return m.flag();
    }

    // double precision values are held in the register pairs (rX, rX + 1)
    // or (rX, rX + 2), with rX holding the upper half
    void set_pair(u32 reg, u32 dist, double val) {
        m.gpr(reg) = d2u(val) >> 32;
        m.gpr(reg + dist) = d2u(val) & 0xffffffff;
    }

    double get_pair(u32 reg, u32 dist) {
        return u2d((u64)m.gpr(reg) << 32 | m.gpr(reg + dist));
    }

    // double precision: (r3, r4) = (r5, r6) <op> (r7, r8)
    double run(insn::fpop op, double a, double b = 0.0) {
        set_pair(5, 1, a);
        set_pair(7, 1, b);
        EXPECT_EQ(m.exec(insn::lfd(op, 3, 5, 7)), STEP_OK);
        return get_pair(3, 1);
    }

    bool compare(insn::fpop op, double a, double b) {
        set_pair(5, 1, a);
        set_pair(7, 1, b);
        EXPECT_EQ(m.exec(insn::lfd(op, 0, 5, 7)), STEP_OK);
        return m.flag();
    }
};

TEST_F(fpu, single_arithmetic) {
    EXPECT_EQ(run(insn::FADD, 1.5f, 2.25f), 3.75f);
    EXPECT_EQ(run(insn::FADD, -1.5f, 1.0f), -0.5f);
    EXPECT_EQ(run(insn::FSUB, 1.5f, 2.25f), -0.75f);
    EXPECT_EQ(run(insn::FMUL, 1.5f, -2.0f), -3.0f);
    EXPECT_EQ(run(insn::FDIV, 1.0f, 4.0f), 0.25f);
    EXPECT_EQ(run(insn::FDIV, 1.0f, 3.0f), 1.0f / 3.0f);
    EXPECT_EQ(run(insn::FREM, 7.5f, 2.0f), 1.5f);
    EXPECT_EQ(run(insn::FREM, -7.5f, 2.0f), -1.5f);
    EXPECT_EQ(flags(), 0);
}

TEST_F(fpu, single_conversion) {
    m.gpr(4) = 42;
    EXPECT_EQ(m.exec(insn::lfs(insn::FITOF, 3, 4, 0)), STEP_OK);
    EXPECT_EQ(u2f(m.gpr(3)), 42.0f);

    m.gpr(4) = -42;
    EXPECT_EQ(m.exec(insn::lfs(insn::FITOF, 3, 4, 0)), STEP_OK);
    EXPECT_EQ(u2f(m.gpr(3)), -42.0f);

    m.gpr(4) = 0x80000000;
    EXPECT_EQ(m.exec(insn::lfs(insn::FITOF, 3, 4, 0)), STEP_OK);
    EXPECT_EQ(u2f(m.gpr(3)), -2147483648.0f);

    // conversion to integer truncates
    EXPECT_EQ(f2u(run(insn::FFTOI, 42.9f)), 42);
    EXPECT_EQ(f2u(run(insn::FFTOI, -42.9f)), (u32)-42);
    EXPECT_EQ(f2u(run(insn::FFTOI, 0.5f)), 0);
    EXPECT_EQ(f2u(run(insn::FFTOI, -0.5f)), 0);
    EXPECT_EQ(f2u(run(insn::FFTOI, -2147483648.0f)), 0x80000000);

    // values that cannot be represented
    EXPECT_EQ(f2u(run(insn::FFTOI, 3e9f)), 0x7fffffff);
    EXPECT_EQ(f2u(run(insn::FFTOI, -3e9f)), 0x80000000);
    EXPECT_EQ(f2u(run(insn::FFTOI, inf32)), 0x7fffffff);
    EXPECT_EQ(f2u(run(insn::FFTOI, -inf32)), 0x80000000);
    EXPECT_EQ(f2u(run(insn::FFTOI, nan32)), 0);
}

TEST_F(fpu, single_compare) {
    EXPECT_TRUE(compare(insn::FSFEQ, 1.5f, 1.5f));
    EXPECT_FALSE(compare(insn::FSFEQ, 1.5f, 2.5f));
    EXPECT_TRUE(compare(insn::FSFEQ, 0.0f, -0.0f));
    EXPECT_TRUE(compare(insn::FSFNE, 1.5f, 2.5f));
    EXPECT_FALSE(compare(insn::FSFNE, 1.5f, 1.5f));
    EXPECT_TRUE(compare(insn::FSFGT, 2.5f, 1.5f));
    EXPECT_FALSE(compare(insn::FSFGT, 1.5f, 1.5f));
    EXPECT_FALSE(compare(insn::FSFGT, -2.5f, 1.5f));
    EXPECT_TRUE(compare(insn::FSFGE, 1.5f, 1.5f));
    EXPECT_FALSE(compare(insn::FSFGE, 1.0f, 1.5f));
    EXPECT_TRUE(compare(insn::FSFLT, -2.5f, 1.5f));
    EXPECT_FALSE(compare(insn::FSFLT, 1.5f, 1.5f));
    EXPECT_TRUE(compare(insn::FSFLE, 1.5f, 1.5f));
    EXPECT_FALSE(compare(insn::FSFLE, 2.5f, 1.5f));

    // comparisons with NaN are unordered
    EXPECT_FALSE(compare(insn::FSFEQ, nan32, nan32));
    EXPECT_TRUE(compare(insn::FSFNE, nan32, nan32));
    EXPECT_FALSE(compare(insn::FSFGT, nan32, 1.0f));
    EXPECT_FALSE(compare(insn::FSFGE, nan32, 1.0f));
    EXPECT_FALSE(compare(insn::FSFLT, nan32, 1.0f));
    EXPECT_FALSE(compare(insn::FSFLE, 1.0f, nan32));
}

TEST_F(fpu, single_flags) {
    EXPECT_EQ(run(insn::FSUB, 1.5f, 1.5f), 0.0f);
    EXPECT_EQ(flags(), FPS_ZF);

    EXPECT_EQ(run(insn::FADD, 1.5f, 1.5f), 3.0f);
    EXPECT_EQ(flags(), 0);

    EXPECT_EQ(run(insn::FMUL, max32, 2.0f), inf32);
    EXPECT_EQ(flags(), FPS_OV | FPS_INF);

    EXPECT_EQ(run(insn::FDIV, 1.0f, 0.0f), inf32);
    EXPECT_EQ(flags(), FPS_DZF | FPS_INF);

    EXPECT_EQ(run(insn::FDIV, -1.0f, 0.0f), -inf32);
    EXPECT_EQ(flags(), FPS_DZF | FPS_INF);

    EXPECT_TRUE(std::isnan(run(insn::FDIV, 0.0f, 0.0f)));
    EXPECT_EQ(flags(), FPS_QNF);

    EXPECT_TRUE(std::isnan(run(insn::FSUB, inf32, inf32)));
    EXPECT_EQ(flags(), FPS_QNF);

    EXPECT_TRUE(std::isnan(run(insn::FADD, nan32, 1.0f)));
    EXPECT_EQ(flags(), FPS_QNF);

    float tiny = run(insn::FMUL, min32, 0.25f);
    EXPECT_GT(tiny, 0.0f);
    EXPECT_LT(tiny, min32);
    EXPECT_EQ(flags(), 0); // exact result, so no underflow

    EXPECT_EQ(run(insn::FMUL, min32, min32), 0.0f);
    EXPECT_EQ(flags(), FPS_UNF | FPS_ZF);

    // flags reflect the most recent operation only
    EXPECT_EQ(run(insn::FADD, 1.0f, 1.0f), 2.0f);
    EXPECT_EQ(flags(), 0);
}

TEST_F(fpu, single_rounding) {
    const float lo = 0x1.555554p-2f; // 1/3 rounded down
    const float hi = 0x1.555556p-2f; // 1/3 rounded up

    m.set_spr(SPR_FPCSR, FPS_RMN);
    EXPECT_EQ(run(insn::FDIV, 1.0f, 3.0f), hi);
    EXPECT_EQ(run(insn::FDIV, -1.0f, 3.0f), -hi);

    m.set_spr(SPR_FPCSR, FPS_RMZ);
    EXPECT_EQ(run(insn::FDIV, 1.0f, 3.0f), lo);
    EXPECT_EQ(run(insn::FDIV, -1.0f, 3.0f), -lo);

    m.set_spr(SPR_FPCSR, FPS_RMU);
    EXPECT_EQ(run(insn::FDIV, 1.0f, 3.0f), hi);
    EXPECT_EQ(run(insn::FDIV, -1.0f, 3.0f), -lo);

    m.set_spr(SPR_FPCSR, FPS_RMD);
    EXPECT_EQ(run(insn::FDIV, 1.0f, 3.0f), lo);
    EXPECT_EQ(run(insn::FDIV, -1.0f, 3.0f), -hi);
    EXPECT_EQ(fpcsr() & 0x6, FPS_RMD);

    // 16777217 cannot be represented in single precision
    m.gpr(4) = 16777217;
    m.set_spr(SPR_FPCSR, FPS_RMU);
    EXPECT_EQ(m.exec(insn::lfs(insn::FITOF, 3, 4, 0)), STEP_OK);
    EXPECT_EQ(u2f(m.gpr(3)), 16777218.0f);
    m.set_spr(SPR_FPCSR, FPS_RMD);
    EXPECT_EQ(m.exec(insn::lfs(insn::FITOF, 3, 4, 0)), STEP_OK);
    EXPECT_EQ(u2f(m.gpr(3)), 16777216.0f);

    // rounding mode of the host must not be affected
    EXPECT_EQ(fegetround(), FE_TONEAREST);
}

TEST_F(fpu, single_exception) {
    m.set_spr(SPR_FPCSR, FPS_FPEE);
    m.set_sr_bits(SR_IEE | SR_TEE);
    u32 pc = m.pc();
    u32 sr = m.sr();

    EXPECT_EQ(run(insn::FADD, 1.0f, 2.0f), 3.0f);
    EXPECT_EQ(m.pc(), pc + 4);

    // result is still written, execution resumes behind the instruction
    EXPECT_EQ(run(insn::FDIV, 1.0f, 0.0f), inf32);
    EXPECT_EQ(m.pc(), VEC_FP);
    EXPECT_EQ(m.spr(SPR_EPCR), pc + 8);
    EXPECT_EQ(m.spr(SPR_ESR), sr);
    EXPECT_EQ(flags(), FPS_DZF | FPS_INF);
    EXPECT_FALSE(m.cpu.is_ext_irq_enabled());

    EXPECT_EQ(m.exec(insn::rfe()), STEP_OK);
    EXPECT_EQ(m.pc(), pc + 8);
    EXPECT_EQ(m.sr(), sr);
}

TEST_F(fpu, exception_in_delay_slot) {
    m.set_spr(SPR_FPCSR, FPS_FPEE);
    m.gpr(4) = f2u(1.0f);
    m.gpr(5) = f2u(0.0f);
    m.load({
        insn::j(8),                     // 0x100
        insn::lfs(insn::FDIV, 3, 4, 5), // 0x104: delay slot
    });

    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(u2f(m.gpr(3)), inf32);
    EXPECT_EQ(m.pc(), VEC_FP);
    EXPECT_EQ(m.spr(SPR_EPCR), 0x100); // need to restart at the jump
    EXPECT_TRUE(m.sr() & SR_DSX);
}

TEST_F(fpu, double_arithmetic) {
    EXPECT_EQ(run(insn::FADD, 1.5, 2.25), 3.75);
    EXPECT_EQ(run(insn::FADD, 1e300, 1e-300), 1e300);
    EXPECT_EQ(run(insn::FSUB, 1.5, 2.25), -0.75);
    EXPECT_EQ(run(insn::FMUL, 1.5, -2.0), -3.0);
    EXPECT_EQ(run(insn::FMUL, 3.141592653589793, 2.0), 6.283185307179586);
    EXPECT_EQ(run(insn::FDIV, 1.0, 4.0), 0.25);
    EXPECT_EQ(run(insn::FDIV, 1.0, 3.0), 1.0 / 3.0);
    EXPECT_EQ(run(insn::FREM, 7.5, 2.0), 1.5);
    EXPECT_EQ(flags(), 0);

    // register holding the upper half comes first
    set_pair(5, 1, 1.0);
    EXPECT_EQ(m.gpr(5), 0x3ff00000);
    EXPECT_EQ(m.gpr(6), 0x00000000);
}

TEST_F(fpu, double_register_pairs) {
    // (r10, r12) = (r14, r15) + (r16, r18)
    set_pair(14, 1, 1.25);
    set_pair(16, 2, 2.5);
    m.gpr(11) = 0x11111111;
    m.gpr(17) = 0x17171717;
    EXPECT_EQ(m.exec(insn::lfd(insn::FADD, 10, 14, 16, 0b101)), STEP_OK);
    EXPECT_EQ(get_pair(10, 2), 3.75);
    EXPECT_EQ(m.gpr(11), 0x11111111);
    EXPECT_EQ(m.gpr(17), 0x17171717);

    // (r20, r21) = (r22, r24) * (r25, r26)
    set_pair(22, 2, 3.0);
    set_pair(25, 1, -0.5);
    EXPECT_EQ(m.exec(insn::lfd(insn::FMUL, 20, 22, 25, 0b010)), STEP_OK);
    EXPECT_EQ(get_pair(20, 1), -1.5);

    // comparing (r22, r24) with (r25, r26)
    EXPECT_EQ(m.exec(insn::lfd(insn::FSFGT, 0, 22, 25, 0b010)), STEP_OK);
    EXPECT_TRUE(m.flag());
    EXPECT_EQ(m.exec(insn::lfd(insn::FSFLT, 0, 22, 25, 0b010)), STEP_OK);
    EXPECT_FALSE(m.flag());

    // last possible register pairs
    set_pair(30, 1, 8.0);
    set_pair(29, 2, 0.5);
    EXPECT_EQ(m.exec(insn::lfd(insn::FMUL, 30, 30, 29, 0b001)), STEP_OK);
    EXPECT_EQ(get_pair(30, 1), 4.0);
}

TEST_F(fpu, double_register_pairs_out_of_range) {
    // register pairs must not reach beyond r31
    const std::vector<u32> invalid = {
        insn::lfd(insn::FADD, 31, 5, 7),
        insn::lfd(insn::FADD, 3, 31, 7),
        insn::lfd(insn::FADD, 3, 5, 31),
        insn::lfd(insn::FADD, 30, 5, 7, 0b100),
        insn::lfd(insn::FMUL, 3, 30, 7, 0b010),
        insn::lfd(insn::FDIV, 3, 5, 30, 0b001),
        insn::lfd(insn::FITOF, 31, 5, 0),
        insn::lfd(insn::FFTOI, 3, 31, 0),
        insn::lfd(insn::FSFEQ, 0, 31, 7),
        insn::lfd(insn::FSFLE, 0, 5, 30, 0b001),
    };

    for (u32 word : invalid) {
        m.set_spr(SPR_NPC, 0x1000);
        EXPECT_EQ(m.exec(word), STEP_OK);
        EXPECT_EQ(m.pc(), 0x700) << "instruction " << std::hex << word;
        EXPECT_EQ(m.spr(SPR_EPCR), 0x1000);
    }
}

TEST_F(fpu, double_conversion) {
    // 64 bit integers are held in register pairs as well
    m.gpr(5) = 0;
    m.gpr(6) = 42;
    EXPECT_EQ(m.exec(insn::lfd(insn::FITOF, 3, 5, 0)), STEP_OK);
    EXPECT_EQ(get_pair(3, 1), 42.0);

    m.gpr(5) = 0xffffffff;
    m.gpr(6) = (u32)-42;
    EXPECT_EQ(m.exec(insn::lfd(insn::FITOF, 3, 5, 0)), STEP_OK);
    EXPECT_EQ(get_pair(3, 1), -42.0);

    m.gpr(5) = 0x00000001;
    m.gpr(6) = 0x00000000;
    EXPECT_EQ(m.exec(insn::lfd(insn::FITOF, 3, 5, 0)), STEP_OK);
    EXPECT_EQ(get_pair(3, 1), 4294967296.0);

    // (r10, r12) = itof(r14, r16)
    m.gpr(14) = 0;
    m.gpr(16) = 7;
    EXPECT_EQ(m.exec(insn::lfd(insn::FITOF, 10, 14, 0, 0b110)), STEP_OK);
    EXPECT_EQ(get_pair(10, 2), 7.0);

    set_pair(5, 1, 42.9);
    EXPECT_EQ(m.exec(insn::lfd(insn::FFTOI, 3, 5, 0)), STEP_OK);
    EXPECT_EQ(m.gpr(3), 0);
    EXPECT_EQ(m.gpr(4), 42);

    set_pair(5, 1, -42.9);
    EXPECT_EQ(m.exec(insn::lfd(insn::FFTOI, 3, 5, 0)), STEP_OK);
    EXPECT_EQ(m.gpr(3), 0xffffffff);
    EXPECT_EQ(m.gpr(4), (u32)-42);

    set_pair(5, 1, 1e12);
    EXPECT_EQ(m.exec(insn::lfd(insn::FFTOI, 3, 5, 0)), STEP_OK);
    EXPECT_EQ((u64)m.gpr(3) << 32 | m.gpr(4), 1000000000000ull);

    // values that cannot be represented
    set_pair(5, 1, 1e30);
    EXPECT_EQ(m.exec(insn::lfd(insn::FFTOI, 3, 5, 0)), STEP_OK);
    EXPECT_EQ(m.gpr(3), 0x7fffffff);
    EXPECT_EQ(m.gpr(4), 0xffffffff);

    set_pair(5, 1, -inf64);
    EXPECT_EQ(m.exec(insn::lfd(insn::FFTOI, 3, 5, 0)), STEP_OK);
    EXPECT_EQ(m.gpr(3), 0x80000000);
    EXPECT_EQ(m.gpr(4), 0x00000000);

    set_pair(5, 1, nan64);
    EXPECT_EQ(m.exec(insn::lfd(insn::FFTOI, 3, 5, 0)), STEP_OK);
    EXPECT_EQ(m.gpr(3), 0);
    EXPECT_EQ(m.gpr(4), 0);
}

TEST_F(fpu, double_compare) {
    EXPECT_TRUE(compare(insn::FSFEQ, 1.5, 1.5));
    EXPECT_FALSE(compare(insn::FSFEQ, 1.5, 2.5));
    EXPECT_TRUE(compare(insn::FSFNE, 1.5, 2.5));
    EXPECT_FALSE(compare(insn::FSFNE, 1.5, 1.5));
    EXPECT_TRUE(compare(insn::FSFGT, 2.5, 1.5));
    EXPECT_FALSE(compare(insn::FSFGT, 1.5, 1.5));
    EXPECT_TRUE(compare(insn::FSFGE, 1.5, 1.5));
    EXPECT_FALSE(compare(insn::FSFGE, 1.0, 1.5));
    EXPECT_TRUE(compare(insn::FSFLT, -2.5, 1.5));
    EXPECT_FALSE(compare(insn::FSFLT, 1.5, 1.5));
    EXPECT_TRUE(compare(insn::FSFLE, 1.5, 1.5));
    EXPECT_FALSE(compare(insn::FSFLE, 2.5, 1.5));

    // values that only differ in their lower half
    EXPECT_TRUE(compare(insn::FSFLT, 1.0, 1.0000000000000002));
    EXPECT_FALSE(compare(insn::FSFEQ, 1.0, 1.0000000000000002));

    EXPECT_FALSE(compare(insn::FSFEQ, nan64, nan64));
    EXPECT_TRUE(compare(insn::FSFNE, nan64, 1.0));
    EXPECT_FALSE(compare(insn::FSFLT, nan64, 1.0));
}

TEST_F(fpu, double_flags) {
    EXPECT_EQ(run(insn::FSUB, 1.5, 1.5), 0.0);
    EXPECT_EQ(flags(), FPS_ZF);

    EXPECT_EQ(run(insn::FMUL, max64, 2.0), inf64);
    EXPECT_EQ(flags(), FPS_OV | FPS_INF);

    EXPECT_EQ(run(insn::FDIV, 1.0, 0.0), inf64);
    EXPECT_EQ(flags(), FPS_DZF | FPS_INF);

    EXPECT_TRUE(std::isnan(run(insn::FDIV, 0.0, 0.0)));
    EXPECT_EQ(flags(), FPS_QNF);

    EXPECT_EQ(run(insn::FMUL, 1e-200, 1e-200), 0.0);
    EXPECT_EQ(flags(), FPS_UNF | FPS_ZF);

    EXPECT_EQ(run(insn::FADD, 1.0, 1.0), 2.0);
    EXPECT_EQ(flags(), 0);
}

TEST_F(fpu, double_rounding) {
    const double lo = 0x1.5555555555555p-2; // 1/3 rounded down
    const double hi = 0x1.5555555555556p-2; // 1/3 rounded up

    m.set_spr(SPR_FPCSR, FPS_RMN);
    EXPECT_EQ(run(insn::FDIV, 1.0, 3.0), lo);
    m.set_spr(SPR_FPCSR, FPS_RMZ);
    EXPECT_EQ(run(insn::FDIV, 1.0, 3.0), lo);
    EXPECT_EQ(run(insn::FDIV, -1.0, 3.0), -lo);
    m.set_spr(SPR_FPCSR, FPS_RMU);
    EXPECT_EQ(run(insn::FDIV, 1.0, 3.0), hi);
    EXPECT_EQ(run(insn::FDIV, -1.0, 3.0), -lo);
    m.set_spr(SPR_FPCSR, FPS_RMD);
    EXPECT_EQ(run(insn::FDIV, 1.0, 3.0), lo);
    EXPECT_EQ(run(insn::FDIV, -1.0, 3.0), -hi);

    EXPECT_EQ(fegetround(), FE_TONEAREST);
}

TEST_F(fpu, double_exception) {
    m.set_spr(SPR_FPCSR, FPS_FPEE);
    u32 pc = m.pc();

    // several flags at once still raise just one exception
    EXPECT_EQ(run(insn::FMUL, 1e-200, 1e-200), 0.0);
    EXPECT_EQ(flags(), FPS_UNF | FPS_ZF);
    EXPECT_EQ(m.pc(), VEC_FP);
    EXPECT_EQ(m.spr(SPR_EPCR), pc + 4);
    EXPECT_EQ(m.spr(SPR_ESR), SR_FO | SR_SM);
}

TEST_F(fpu, multiply_add) {
    // result is kept inside the fpu, make sure nothing else is touched
    for (u32 i = 1; i < 32; i++)
        m.gpr(i) = f2u(1.5f * i);

    EXPECT_EQ(m.exec(insn::lfs(insn::FMADD, 3, 4, 5)), STEP_OK);
    EXPECT_EQ(m.exec(insn::lfd(insn::FMADD, 3, 5, 7)), STEP_OK);

    for (u32 i = 1; i < 32; i++)
        EXPECT_EQ(m.gpr(i), f2u(1.5f * i)) << "r" << i;
}
