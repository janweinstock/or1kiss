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

enum : u32 {
    VEC_RESET = 0x100,
    VEC_BUS_ERROR = 0x200,
    VEC_TICK = 0x500,
    VEC_ALIGNMENT = 0x600,
    VEC_ILLEGAL = 0x700,
    VEC_EXTERNAL = 0x800,
    VEC_SYSCALL = 0xc00,
    VEC_TRAP = 0xe00,
};

class core : public Test
{
public:
    machine m;
};

TEST_F(core, reset) {
    EXPECT_EQ(m.pc(), VEC_RESET);
    EXPECT_EQ(m.sr(), SR_FO | SR_SM);
    EXPECT_TRUE(m.cpu.is_supervisor());
    EXPECT_FALSE(m.cpu.is_dmmu_active());
    EXPECT_FALSE(m.cpu.is_immu_active());
    EXPECT_FALSE(m.cpu.is_ext_irq_enabled());
    EXPECT_FALSE(m.cpu.is_tick_irq_enabled());
    EXPECT_EQ(m.cpu.get_num_instructions(), 0);
    EXPECT_EQ(m.cpu.get_num_cycles(), 0);
    EXPECT_EQ(m.cpu.get_env(), &m.env);
    for (int i = 0; i < 32; i++)
        EXPECT_EQ(m.gpr(i), 0) << "r" << i;
}

TEST_F(core, counters) {
    m.load({ insn::nop(), insn::nop(), insn::nop(), insn::nop() });
    EXPECT_EQ(m.step(3), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_RESET + 12);
    EXPECT_EQ(m.cpu.get_num_instructions(), 3);
    EXPECT_EQ(m.cpu.get_num_cycles(), 3);
    EXPECT_EQ(m.cpu.get_num_compiles(), 3);

    unsigned int cycles = 1;
    EXPECT_EQ(m.cpu.step(cycles), STEP_OK);
    EXPECT_EQ(cycles, 1);
    EXPECT_EQ(m.cpu.get_num_instructions(), 4);

    m.cpu.reset_instructions();
    m.cpu.reset_cycles();
    m.cpu.reset_compiles();
    EXPECT_EQ(m.cpu.get_num_instructions(), 0);
    EXPECT_EQ(m.cpu.get_num_cycles(), 0);
    EXPECT_EQ(m.cpu.get_num_compiles(), 0);
}

TEST_F(core, jump) {
    m.load({
        insn::j(3),          // 0x100: jump to 0x10c
        insn::addi(3, 0, 1), // 0x104: delay slot
        insn::addi(4, 0, 1), // 0x108: skipped
        insn::addi(5, 0, 1), // 0x10c: jump target
    });

    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), 0x104);
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), 0x10c);
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), 0x110);

    EXPECT_EQ(m.gpr(3), 1);
    EXPECT_EQ(m.gpr(4), 0);
    EXPECT_EQ(m.gpr(5), 1);
    EXPECT_EQ(m.gpr(9), 0);
}

TEST_F(core, jump_backwards) {
    m.load({
        insn::nop(),         // 0x100
        insn::addi(3, 3, 1), // 0x104
        insn::j(-1),         // 0x108: jump to 0x104
        insn::addi(4, 4, 1), // 0x10c: delay slot
    });

    EXPECT_EQ(m.step(1 + 3 * 10), STEP_OK);
    EXPECT_EQ(m.pc(), 0x104);
    EXPECT_EQ(m.gpr(3), 10);
    EXPECT_EQ(m.gpr(4), 10);
}

TEST_F(core, jump_and_link) {
    m.load({
        insn::jal(4),        // 0x100: call 0x110
        insn::addi(3, 0, 1), // 0x104: delay slot
        insn::addi(4, 0, 1), // 0x108: return address
        insn::nop(),         // 0x10c
        insn::jr(9),         // 0x110: return
        insn::addi(5, 0, 1), // 0x114: delay slot
    });

    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), 0x110);
    EXPECT_EQ(m.gpr(9), 0x108);
    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), 0x108);
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.gpr(3), 1);
    EXPECT_EQ(m.gpr(4), 1);
    EXPECT_EQ(m.gpr(5), 1);
}

TEST_F(core, jump_register) {
    m.load({
        insn::ori(6, 0, 0x200), // 0x100
        insn::jalr(6),          // 0x104: call 0x200
        insn::nop(),            // 0x108: delay slot
    });

    EXPECT_EQ(m.step(3), STEP_OK);
    EXPECT_EQ(m.pc(), 0x200);
    EXPECT_EQ(m.gpr(9), 0x10c);

    m.load({ insn::jr(9), insn::nop() }, 0x200);
    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), 0x10c);
}

TEST_F(core, branch) {
    m.load({
        insn::sfi(insn::EQ, 0, 0), // 0x100: set flag
        insn::bnf(4),              // 0x104: not taken
        insn::nop(),               // 0x108
        insn::bf(3),               // 0x10c: branch to 0x118
        insn::addi(3, 0, 1),       // 0x110: delay slot
        insn::addi(4, 0, 1),       // 0x114: skipped
        insn::sfi(insn::NE, 0, 0), // 0x118: clear flag
        insn::bf(4),               // 0x11c: not taken
        insn::nop(),               // 0x120
        insn::bnf(-10),            // 0x124: branch to 0xfc
        insn::addi(5, 0, 1),       // 0x128: delay slot
    });

    EXPECT_EQ(m.step(3), STEP_OK);
    EXPECT_EQ(m.pc(), 0x10c);
    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), 0x118);
    EXPECT_EQ(m.gpr(3), 1);
    EXPECT_EQ(m.gpr(4), 0);
    EXPECT_EQ(m.step(3), STEP_OK);
    EXPECT_EQ(m.pc(), 0x124);
    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), 0xfc);
    EXPECT_EQ(m.gpr(5), 1);
}

TEST_F(core, load_store_word) {
    m.gpr(4) = 0x2000;
    m.gpr(5) = 0x12345678;
    EXPECT_EQ(m.exec(insn::sw(4, 5, 8)), STEP_OK);
    EXPECT_EQ(m.env.read8(0x2008), 0x12); // memory is big endian
    EXPECT_EQ(m.env.read8(0x2009), 0x34);
    EXPECT_EQ(m.env.read8(0x200a), 0x56);
    EXPECT_EQ(m.env.read8(0x200b), 0x78);

    EXPECT_EQ(m.exec(insn::lwz(6, 4, 8)), STEP_OK);
    EXPECT_EQ(m.gpr(6), 0x12345678);
    EXPECT_EQ(m.exec(insn::lws(7, 4, 8)), STEP_OK);
    EXPECT_EQ(m.gpr(7), 0x12345678);

    // negative offsets
    m.gpr(4) = 0x2010;
    EXPECT_EQ(m.exec(insn::lwz(8, 4, -8)), STEP_OK);
    EXPECT_EQ(m.gpr(8), 0x12345678);
    m.gpr(5) = 0xcafebabe;
    EXPECT_EQ(m.exec(insn::sw(4, 5, -4)), STEP_OK);
    EXPECT_EQ(m.env.read32(0x200c), 0xcafebabe);
    EXPECT_EQ(m.env.read32(0x2008), 0x12345678);
}

TEST_F(core, load_store_halfword) {
    m.gpr(4) = 0x2000;
    m.gpr(5) = 0x1234abcd;
    m.env.write32(0x2000, 0xffffffff);
    EXPECT_EQ(m.exec(insn::sh(4, 5, 2)), STEP_OK);
    EXPECT_EQ(m.env.read32(0x2000), 0xffffabcd);

    EXPECT_EQ(m.exec(insn::lhz(6, 4, 2)), STEP_OK);
    EXPECT_EQ(m.gpr(6), 0x0000abcd);
    EXPECT_EQ(m.exec(insn::lhs(7, 4, 2)), STEP_OK);
    EXPECT_EQ(m.gpr(7), 0xffffabcd);

    m.env.write16(0x2004, 0x7fff);
    EXPECT_EQ(m.exec(insn::lhs(7, 4, 4)), STEP_OK);
    EXPECT_EQ(m.gpr(7), 0x00007fff);
}

TEST_F(core, load_store_byte) {
    m.gpr(4) = 0x2000;
    m.gpr(5) = 0x12345680;
    m.env.write32(0x2000, 0xffffffff);
    EXPECT_EQ(m.exec(insn::sb(4, 5, 1)), STEP_OK);
    EXPECT_EQ(m.env.read32(0x2000), 0xff80ffff);

    EXPECT_EQ(m.exec(insn::lbz(6, 4, 1)), STEP_OK);
    EXPECT_EQ(m.gpr(6), 0x00000080);
    EXPECT_EQ(m.exec(insn::lbs(7, 4, 1)), STEP_OK);
    EXPECT_EQ(m.gpr(7), 0xffffff80);

    m.env.write8(0x2003, 0x7f);
    EXPECT_EQ(m.exec(insn::lbs(7, 4, 3)), STEP_OK);
    EXPECT_EQ(m.gpr(7), 0x0000007f);
}

TEST_F(core, load_store_atomic) {
    m.gpr(4) = 0x2000;
    m.gpr(5) = 0x11111111;
    m.env.write32(0x2000, 0x22222222);

    // store without reservation must fail
    EXPECT_EQ(m.exec(insn::swa(4, 5, 0)), STEP_OK);
    EXPECT_FALSE(m.flag());
    EXPECT_EQ(m.env.read32(0x2000), 0x22222222);
    EXPECT_EQ(m.cpu.get_num_swa(), 1);
    EXPECT_EQ(m.cpu.get_num_swa_failed(), 1);

    // regular load-linked, store-conditional sequence
    EXPECT_EQ(m.exec(insn::lwa(6, 4, 0)), STEP_OK);
    EXPECT_EQ(m.gpr(6), 0x22222222);
    EXPECT_EQ(m.exec(insn::swa(4, 5, 0)), STEP_OK);
    EXPECT_TRUE(m.flag());
    EXPECT_EQ(m.env.read32(0x2000), 0x11111111);
    EXPECT_EQ(m.cpu.get_num_lwa(), 1);
    EXPECT_EQ(m.cpu.get_num_swa(), 2);
    EXPECT_EQ(m.cpu.get_num_swa_failed(), 1);

    // store must fail if the memory was changed in between
    EXPECT_EQ(m.exec(insn::lwa(6, 4, 0)), STEP_OK);
    m.env.write32(0x2000, 0x33333333);
    EXPECT_EQ(m.exec(insn::swa(4, 5, 0)), STEP_OK);
    EXPECT_FALSE(m.flag());
    EXPECT_EQ(m.env.read32(0x2000), 0x33333333);
    EXPECT_EQ(m.cpu.get_num_swa_failed(), 2);

    // store to a different address must fail
    EXPECT_EQ(m.exec(insn::lwa(6, 4, 0)), STEP_OK);
    EXPECT_EQ(m.exec(insn::swa(4, 5, 4)), STEP_OK);
    EXPECT_FALSE(m.flag());
    EXPECT_EQ(m.env.read32(0x2004), 0);

    m.cpu.reset_exclusive();
    EXPECT_EQ(m.cpu.get_num_lwa(), 0);
    EXPECT_EQ(m.cpu.get_num_swa(), 0);
    EXPECT_EQ(m.cpu.get_num_swa_failed(), 0);
}

TEST_F(core, exception_alignment) {
    m.gpr(4) = 0x2000;
    m.gpr(6) = 0x55555555;
    EXPECT_EQ(m.exec(insn::lwz(6, 4, 2)), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_ALIGNMENT);
    EXPECT_EQ(m.spr(SPR_EPCR), VEC_RESET);
    EXPECT_EQ(m.spr(SPR_EEAR), 0x2002);
    EXPECT_EQ(m.spr(SPR_ESR), SR_FO | SR_SM);
    EXPECT_EQ(m.gpr(6), 0x55555555);

    EXPECT_EQ(m.exec(insn::sh(4, 6, 1)), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_ALIGNMENT);
    EXPECT_EQ(m.spr(SPR_EPCR), VEC_ALIGNMENT);
    EXPECT_EQ(m.spr(SPR_EEAR), 0x2001);
    EXPECT_EQ(m.env.read32(0x2000), 0);

    // jumping to an unaligned address
    m.gpr(4) = 0x2002;
    m.load({ insn::jr(4), insn::nop() }, VEC_ALIGNMENT);
    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_ALIGNMENT);
    EXPECT_EQ(m.spr(SPR_EEAR), 0x2002);
}

TEST_F(core, exception_bus_error) {
    m.gpr(4) = m.env.size();
    EXPECT_EQ(m.exec(insn::lwz(6, 4, 0)), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_BUS_ERROR);
    EXPECT_EQ(m.spr(SPR_EPCR), VEC_RESET);
    EXPECT_EQ(m.spr(SPR_EEAR), m.env.size());

    EXPECT_EQ(m.exec(insn::sw(4, 6, 0x100)), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_BUS_ERROR);
    EXPECT_EQ(m.spr(SPR_EPCR), VEC_BUS_ERROR);
    EXPECT_EQ(m.spr(SPR_EEAR), m.env.size() + 0x100);

    // fetching instructions from outside of memory
    m.load({ insn::jr(4), insn::nop() }, VEC_BUS_ERROR);
    EXPECT_EQ(m.step(3), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_BUS_ERROR);
    EXPECT_EQ(m.spr(SPR_EPCR), m.env.size());
    EXPECT_EQ(m.spr(SPR_EEAR), m.env.size());
}

TEST_F(core, exception_illegal_instruction) {
    EXPECT_EQ(m.exec(0x80000000), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_ILLEGAL);
    EXPECT_EQ(m.spr(SPR_EPCR), VEC_RESET);
    EXPECT_EQ(m.spr(SPR_EEAR), VEC_RESET);
}

TEST_F(core, exception_syscall) {
    m.set_sr_bits(SR_IEE | SR_TEE | SR_F);
    m.set_sr_bits(SR_SM, false);
    EXPECT_FALSE(m.cpu.is_supervisor());

    EXPECT_EQ(m.exec(insn::sys(1)), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_SYSCALL);
    EXPECT_EQ(m.spr(SPR_EPCR), VEC_RESET + 4);
    EXPECT_EQ(m.spr(SPR_ESR), SR_FO | SR_IEE | SR_TEE | SR_F);
    EXPECT_EQ(m.sr(), SR_FO | SR_SM | SR_F);
    EXPECT_TRUE(m.cpu.is_supervisor());

    // return from exception restores the previous state
    EXPECT_EQ(m.exec(insn::rfe()), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_RESET + 4);
    EXPECT_EQ(m.sr(), SR_FO | SR_IEE | SR_TEE | SR_F);
    EXPECT_FALSE(m.cpu.is_supervisor());
}

TEST_F(core, exception_trap) {
    EXPECT_EQ(m.exec(insn::trap(0)), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_TRAP);
    EXPECT_EQ(m.spr(SPR_EPCR), VEC_RESET);
    EXPECT_FALSE(m.sr() & SR_DSX);
}

TEST_F(core, exception_in_delay_slot) {
    m.load({
        insn::j(8),    // 0x100
        insn::trap(0), // 0x104: delay slot
    });

    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_TRAP);
    EXPECT_EQ(m.spr(SPR_EPCR), 0x100); // need to restart at the jump
    EXPECT_TRUE(m.sr() & SR_DSX);
    EXPECT_FALSE(m.spr(SPR_ESR) & SR_DSX);

    // the outstanding jump must have been cancelled
    m.load({ insn::nop(), insn::nop() }, VEC_TRAP);
    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_TRAP + 8);
}

TEST_F(core, syscall_in_delay_slot) {
    m.load({
        insn::j(8),   // 0x100
        insn::sys(0), // 0x104: delay slot
    });

    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_SYSCALL);
    EXPECT_EQ(m.spr(SPR_EPCR), 0x100); // need to restart at the jump
    EXPECT_TRUE(m.sr() & SR_DSX);
    EXPECT_FALSE(m.spr(SPR_ESR) & SR_DSX);

    // the outstanding jump must have been cancelled
    m.load({ insn::nop(), insn::nop() }, VEC_SYSCALL);
    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_SYSCALL + 8);
}

TEST_F(core, exception_vector_base) {
    m.set_spr(SPR_EVBAR, 0x4000);
    EXPECT_EQ(m.spr(SPR_EVBAR), 0x4000);
    EXPECT_EQ(m.exec(insn::trap(0)), STEP_OK);
    EXPECT_EQ(m.pc(), 0x4000 + VEC_TRAP);

    m.set_sr_bits(SR_EPH);
    EXPECT_EQ(m.exec(insn::trap(0)), STEP_OK);
    EXPECT_EQ(m.pc(), 0xf0000000 + 0x4000 + VEC_TRAP);
}

TEST_F(core, nop_exit) {
    m.load({
        insn::addi(3, 0, 42),
        insn::nop(NOP_EXIT),
        insn::addi(3, 0, 43),
    });

    internal::CaptureStdout();
    EXPECT_EQ(m.cpu.run(), STEP_EXIT);
    EXPECT_EQ(internal::GetCapturedStdout(), "(or1kiss) exit(42)\n");
    EXPECT_EQ(m.gpr(3), 42);
    EXPECT_EQ(m.cpu.get_num_instructions(), 1);

    m.load({ insn::nop(NOP_SILENT_EXIT) }, m.pc());
    internal::CaptureStdout();
    EXPECT_EQ(m.cpu.run(), STEP_EXIT);
    EXPECT_EQ(internal::GetCapturedStdout(), "(or1kiss) silent exit(42)\n");
}

TEST_F(core, nop_output) {
    m.gpr(3) = 'x';
    internal::CaptureStdout();
    EXPECT_EQ(m.exec(insn::nop(NOP_PUTC)), STEP_OK);
    EXPECT_EQ(internal::GetCapturedStdout(), "x");

    m.gpr(3) = 0xabcd;
    internal::CaptureStdout();
    EXPECT_EQ(m.exec(insn::nop(NOP_REPORT)), STEP_OK);
    EXPECT_EQ(internal::GetCapturedStdout(), "(or1kiss) report(0x0000abcd)\n");

    const char* str = "hello world";
    memcpy(m.env.data() + 0x3000, str, strlen(str) + 1);
    m.gpr(3) = 0x3000;
    internal::CaptureStdout();
    EXPECT_EQ(m.exec(insn::nop(NOP_PUTS)), STEP_OK);
    EXPECT_EQ(internal::GetCapturedStdout(), str);
}

TEST_F(core, nop_info) {
    m.gpr(11) = 0;
    EXPECT_EQ(m.exec(insn::nop(NOP_OR1KSIM)), STEP_OK);
    EXPECT_NE(m.gpr(11), 0);

    m.load({ insn::nop(), insn::nop(), insn::nop(NOP_GET_TICKS) }, m.pc());
    EXPECT_EQ(m.step(3), STEP_OK);
    EXPECT_EQ(m.gpr(11), 4);
    EXPECT_EQ(m.gpr(12), 0);

    m.cpu.set_clock(50000000); // 50MHz
    EXPECT_EQ(m.cpu.get_clock(), 50000000);
    EXPECT_EQ(m.exec(insn::nop(NOP_GET_PS)), STEP_OK);
    EXPECT_EQ(m.gpr(11), 20000);

    internal::CaptureStdout();
    EXPECT_EQ(m.exec(insn::nop(NOP_CNT_RESET)), STEP_OK);
    internal::GetCapturedStdout();
    EXPECT_EQ(m.cpu.get_num_instructions(), 0);

    // unknown nop codes must be ignored
    EXPECT_EQ(m.exec(insn::nop(0xffff)), STEP_OK);
}

TEST_F(core, breakpoint) {
    m.load({
        insn::addi(3, 3, 1), // 0x100
        insn::addi(3, 3, 1), // 0x104
        insn::addi(3, 3, 1), // 0x108
        insn::addi(3, 3, 1), // 0x10c
        insn::nop(NOP_EXIT), // 0x110
    });

    m.cpu.insert_breakpoint(0x108);
    m.cpu.insert_breakpoint(0x108); // no duplicates
    EXPECT_THAT(m.cpu.get_breakpoints(), ElementsAre(0x108));

    EXPECT_EQ(m.cpu.run(), STEP_BREAKPOINT);
    EXPECT_EQ(m.pc(), 0x108);
    EXPECT_EQ(m.gpr(3), 2);

    m.cpu.remove_breakpoint(0x108);
    m.cpu.remove_breakpoint(0x200); // not present
    EXPECT_TRUE(m.cpu.get_breakpoints().empty());

    internal::CaptureStdout();
    EXPECT_EQ(m.cpu.run(), STEP_EXIT);
    internal::GetCapturedStdout();
    EXPECT_EQ(m.gpr(3), 4);
}

TEST_F(core, breakpoint_after_jump) {
    m.load({
        insn::j(4),          // 0x100: jump to 0x110
        insn::nop(),         // 0x104
        insn::nop(),         // 0x108
        insn::nop(),         // 0x10c
        insn::addi(3, 3, 1), // 0x110
        insn::nop(NOP_EXIT), // 0x114
    });

    m.cpu.insert_breakpoint(0x110);
    EXPECT_EQ(m.cpu.run(), STEP_BREAKPOINT);
    EXPECT_EQ(m.pc(), 0x110);
    EXPECT_EQ(m.gpr(3), 0);
}

TEST_F(core, watchpoint) {
    m.load({
        insn::ori(4, 0, 0x2000), // 0x100
        insn::ori(5, 0, 0xabcd), // 0x104
        insn::sw(4, 5, 0x10),    // 0x108: no hit
        insn::lwz(6, 4, 4),      // 0x10c: no hit
        insn::sw(4, 5, 4),       // 0x110: write hit
        insn::lhz(6, 4, 0x12),   // 0x114: read hit
        insn::nop(NOP_EXIT),     // 0x118
    });

    watchpoint_event event;
    EXPECT_FALSE(m.cpu.get_watchpoint_event(event));

    m.cpu.insert_watchpoint_w(0x2004, 4);
    m.cpu.insert_watchpoint_r(0x2010, 4);
    EXPECT_EQ(m.cpu.get_watchpoints_w().size(), 1);
    EXPECT_EQ(m.cpu.get_watchpoints_r().size(), 1);

    EXPECT_EQ(m.cpu.run(), STEP_WATCHPOINT);
    EXPECT_EQ(m.pc(), 0x114);
    ASSERT_TRUE(m.cpu.get_watchpoint_event(event));
    EXPECT_EQ(event.addr, 0x2004);
    EXPECT_EQ(event.size, 4);
    EXPECT_TRUE(event.iswr);
    EXPECT_EQ(event.wval, 0xabcd);

    EXPECT_EQ(m.cpu.run(), STEP_WATCHPOINT);
    EXPECT_EQ(m.pc(), 0x118);
    ASSERT_TRUE(m.cpu.get_watchpoint_event(event));
    EXPECT_EQ(event.addr, 0x2012);
    EXPECT_EQ(event.size, 2);
    EXPECT_FALSE(event.iswr);

    m.cpu.remove_watchpoint_w(0x2004, 4);
    m.cpu.remove_watchpoint_r(0x2010, 4);
    EXPECT_TRUE(m.cpu.get_watchpoints_w().empty());
    EXPECT_TRUE(m.cpu.get_watchpoints_r().empty());

    internal::CaptureStdout();
    EXPECT_EQ(m.cpu.run(), STEP_EXIT);
    internal::GetCapturedStdout();
}

TEST_F(core, watchpoint_overlap) {
    watchpoint wp = { 0x1000, 4 };
    EXPECT_TRUE(wp.overlaps(0x1000, 4));
    EXPECT_TRUE(wp.overlaps(0x1003, 1));
    EXPECT_TRUE(wp.overlaps(0x0ffe, 4));
    EXPECT_TRUE(wp.overlaps(0x0ff0, 0x100));
    EXPECT_FALSE(wp.overlaps(0x1004, 4));
    EXPECT_FALSE(wp.overlaps(0x0ffc, 4));
    EXPECT_TRUE(wp.overlaps({ 0x1002, 2 }));
    EXPECT_FALSE(wp.overlaps({ 0x1004, 2 }));
}

TEST_F(core, decode_cache) {
    m.load({
        insn::addi(3, 3, 1), // 0x100
        insn::j(-1),         // 0x104: jump to 0x100
        insn::nop(),         // 0x108
    });

    EXPECT_EQ(m.step(30), STEP_OK);
    EXPECT_EQ(m.gpr(3), 10);
    EXPECT_EQ(m.cpu.get_num_compiles(), 3);
    EXPECT_FLOAT_EQ(m.cpu.get_decode_cache_hit_rate(), 0.9f);

    // changing code is only picked up after invalidating the cache
    m.env.write32(0x100, insn::addi(3, 3, 100));
    EXPECT_EQ(m.step(3), STEP_OK);
    EXPECT_EQ(m.gpr(3), 11);

    m.set_spr(SPR_ICBIR, 0x100);
    EXPECT_EQ(m.step(3), STEP_OK);
    EXPECT_EQ(m.gpr(3), 111);
    EXPECT_GT(m.cpu.get_num_compiles(), 3);
}

TEST(core_nocache, decode_cache_disabled) {
    machine m(0x10000, true, DECODE_CACHE_OFF);
    m.load({
        insn::addi(3, 3, 1), // 0x100
        insn::j(-1),         // 0x104: jump to 0x100
        insn::nop(),         // 0x108
    });

    EXPECT_EQ(m.step(30), STEP_OK);
    EXPECT_EQ(m.gpr(3), 10);
    EXPECT_EQ(m.cpu.get_num_compiles(), 30);
    EXPECT_FLOAT_EQ(m.cpu.get_decode_cache_hit_rate(), 0.0f);

    // changing code is picked up immediately
    m.env.write32(0x100, insn::addi(3, 3, 100));
    EXPECT_EQ(m.step(3), STEP_OK);
    EXPECT_EQ(m.gpr(3), 110);
}

TEST(core_nodmi, transactions) {
    // without direct memory pointers everything goes via transactions
    machine m(0x10000, false);
    m.load({
        insn::ori(4, 0, 0x2000),
        insn::ori(5, 0, 0x1234),
        insn::sw(4, 5, 0),
        insn::lwz(6, 4, 0),
        insn::sh(4, 5, 6),
        insn::lbz(7, 4, 7),
    });

    EXPECT_EQ(m.step(6), STEP_OK);
    EXPECT_EQ(m.gpr(6), 0x1234);
    EXPECT_EQ(m.gpr(7), 0x34);
    EXPECT_EQ(m.env.read32(0x2000), 0x1234);
    EXPECT_EQ(m.env.read16(0x2006), 0x1234);
    EXPECT_EQ(m.env.num_transactions, 6 + 4);

    // bus errors are reported via the transaction response
    m.gpr(4) = m.env.size();
    EXPECT_EQ(m.exec(insn::lwz(6, 4, 0)), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_BUS_ERROR);
}

TEST_F(core, trace) {
    std::stringstream ss;
    m.cpu.trace(ss);
    EXPECT_THROW(m.cpu.trace(ss), or1kiss::exception);

    m.gpr(4) = 2;
    EXPECT_EQ(m.exec(insn::addi(3, 4, 5)), STEP_OK);
    EXPECT_THAT(ss.str(), HasSubstr("l.addi"));
    EXPECT_THAT(ss.str(), HasSubstr("00000100"));
}
