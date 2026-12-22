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
    VEC_DATA_PAGE_FAULT = 0x300,
    VEC_INSN_PAGE_FAULT = 0x400,
    VEC_TICK = 0x500,
    VEC_EXTERNAL = 0x800,
    VEC_DTLB_MISS = 0x900,
    VEC_ITLB_MISS = 0xa00,
};

class sys : public Test
{
public:
    machine m;

    void fill_nops(u32 addr, u32 count) {
        m.load(std::vector<u32>(count, insn::nop()), addr);
    }
};

TEST_F(sys, spr_helpers) {
    EXPECT_EQ(spr_group(SPR_TTMR), 10);
    EXPECT_EQ(spr_regno(SPR_TTCR), 1);
    EXPECT_EQ(spr_group(SPR_SR), 0);
    EXPECT_EQ(spr_regno(SPR_SR), 17);

    EXPECT_TRUE(spr_super_read(SPR_VR));
    EXPECT_FALSE(spr_super_write(SPR_VR));
    EXPECT_FALSE(spr_user_read(SPR_VR));
    EXPECT_FALSE(spr_user_write(SPR_VR));

    EXPECT_TRUE(spr_check_access(SPR_SR, true, true));
    EXPECT_FALSE(spr_check_access(SPR_SR, true, false));
    EXPECT_FALSE(spr_check_access(SPR_SR, false, false));
    EXPECT_FALSE(spr_check_access(SPR_DTLBEIR, false, true));
    EXPECT_TRUE(spr_check_access(SPR_DTLBEIR, true, true));
    EXPECT_TRUE(spr_check_access(SPR_DCBFR, true, false));
    EXPECT_TRUE(spr_check_access(SPR_GPR + 5, true, true));
    EXPECT_FALSE(spr_check_access(SPR_GPR + 5, true, false));
    EXPECT_TRUE(spr_check_access(SPR_DTLBW0MR + 3, false, true));
    EXPECT_FALSE(spr_check_access(SPR_ITLBW3TR + 127, false, false));
}

TEST_F(sys, spr_identification) {
    EXPECT_EQ(m.spr(SPR_VR), (u32)OR1KISS_REG_VERSION);
    EXPECT_EQ(m.spr(SPR_VR2), (u32)OR1KISS_CPU_VERSION);
    EXPECT_EQ(m.spr(SPR_AVR), (u32)OR1KISS_ARCH_VERSION);

    u32 upr = m.spr(SPR_UPR);
    EXPECT_TRUE(upr & UPR_UP);
    EXPECT_TRUE(upr & UPR_DMP);
    EXPECT_TRUE(upr & UPR_IMP);
    EXPECT_TRUE(upr & UPR_MP);
    EXPECT_TRUE(upr & UPR_PICP);
    EXPECT_TRUE(upr & UPR_PMP);
    EXPECT_TRUE(upr & UPR_TTP);

    u32 cpucfg = m.spr(SPR_CPUCFGR);
    EXPECT_TRUE(cpucfg & CPUCFGR_OB32S);
    EXPECT_TRUE(cpucfg & CPUCFGR_OF32S);
    EXPECT_TRUE(cpucfg & CPUCFGR_AVRP);
    EXPECT_TRUE(cpucfg & CPUCFGR_EVBARP);
    EXPECT_FALSE(cpucfg & CPUCFGR_ND);

    m.cpu.set_core_id(3);
    m.cpu.set_numcores(4);
    EXPECT_EQ(m.cpu.get_core_id(), 3);
    EXPECT_EQ(m.cpu.get_numcores(), 4);
    EXPECT_EQ(m.spr(SPR_COREID), 3);
    EXPECT_EQ(m.spr(SPR_NUMCORES), 4);

    // identification registers cannot be changed
    internal::CaptureStderr();
    for (u32 reg :
         { SPR_VR, SPR_VR2, SPR_AVR, SPR_UPR, SPR_CPUCFGR, SPR_DMMUCFGR,
           SPR_IMMUCFGR, SPR_DCCFGR, SPR_ICCFGR, SPR_COREID, SPR_NUMCORES }) {
        u32 val = m.spr(reg);
        m.set_spr(reg, ~val);
        EXPECT_EQ(m.spr(reg), val) << "spr " << reg;
    }

    internal::GetCapturedStderr();
}

TEST_F(sys, spr_read_write) {
    for (u32 reg : std::vector<u32>{ SPR_EPCR, SPR_EEAR, SPR_ESR, SPR_EVBAR,
                                     SPR_AECR, SPR_AESR, SPR_FPCSR, SPR_MACLO,
                                     SPR_MACHI, SPR_NPC, SPR_PPC, SPR_GPR + 0u,
                                     SPR_GPR + 31u, SPR_GPR + 511u }) {
        m.set_spr(reg, 0x12345678 + reg);
        EXPECT_EQ(m.spr(reg), 0x12345678 + reg) << "spr " << reg;
    }

    // unknown registers read as zero and ignore writes
    internal::CaptureStderr();
    m.set_spr(SPG_DBG + 5, 0x1234);
    EXPECT_EQ(m.spr(SPG_DBG + 5), 0);
    EXPECT_THAT(internal::GetCapturedStderr(), HasSubstr("ignoring SPR"));
}

TEST_F(sys, spr_instructions) {
    m.gpr(4) = 0xabcd0000;
    m.gpr(5) = SPR_EPCR;
    EXPECT_EQ(m.exec(insn::mtspr(0, 4, SPR_EEAR)), STEP_OK);
    EXPECT_EQ(m.spr(SPR_EEAR), 0xabcd0000);
    EXPECT_EQ(m.exec(insn::mfspr(6, 0, SPR_EEAR)), STEP_OK);
    EXPECT_EQ(m.gpr(6), 0xabcd0000);

    // register number is the immediate or'ed with the register operand
    EXPECT_EQ(m.exec(insn::mtspr(5, 4, 0)), STEP_OK);
    EXPECT_EQ(m.spr(SPR_EPCR), 0xabcd0000);
    EXPECT_EQ(m.exec(insn::mfspr(7, 5, 0)), STEP_OK);
    EXPECT_EQ(m.gpr(7), 0xabcd0000);

    // immediates with bit 11 and above select the register group
    m.gpr(4) = 0x55;
    EXPECT_EQ(m.exec(insn::mtspr(0, 4, SPR_MACLO)), STEP_OK);
    EXPECT_EQ(m.spr(SPR_MACLO), 0x55);
    EXPECT_EQ(m.exec(insn::mfspr(8, 0, SPR_MACLO)), STEP_OK);
    EXPECT_EQ(m.gpr(8), 0x55);
}

TEST_F(sys, spr_user_mode) {
    m.set_spr(SPR_EEAR, 0x1234);
    m.set_sr_bits(SR_SM, false);
    m.gpr(4) = 0xffffffff;
    m.gpr(6) = 0x55;

    // privileged registers are not accessible from user mode
    internal::CaptureStderr();
    EXPECT_EQ(m.exec(insn::mfspr(6, 0, SPR_EEAR)), STEP_OK);
    EXPECT_EQ(m.gpr(6), 0);
    EXPECT_EQ(m.exec(insn::mtspr(0, 4, SPR_EEAR)), STEP_OK);
    EXPECT_EQ(m.spr(SPR_EEAR), 0x1234);
    EXPECT_EQ(m.exec(insn::mtspr(0, 4, SPR_SR)), STEP_OK);
    EXPECT_FALSE(m.cpu.is_supervisor());
    EXPECT_THAT(internal::GetCapturedStderr(), HasSubstr("illegal attempt"));

    // unless user mode read access has been granted
    m.set_sr_bits(SR_SUMRA);
    EXPECT_EQ(m.exec(insn::mfspr(6, 0, SPR_EEAR)), STEP_OK);
    EXPECT_EQ(m.gpr(6), 0x1234);
}

TEST_F(sys, status_fixed_one) {
    m.gpr(4) = SR_SM;
    EXPECT_EQ(m.exec(insn::mtspr(0, 4, SPR_SR)), STEP_OK);
    EXPECT_EQ(m.sr(), SR_SM | SR_FO);
}

TEST_F(sys, interrupt_level) {
    fill_nops(0x100, 8);
    fill_nops(VEC_EXTERNAL, 8);
    EXPECT_TRUE(m.cpu.is_pic_level());
    EXPECT_FALSE(m.cpu.is_pic_edge());

    // masked interrupts must not do anything
    m.set_sr_bits(SR_IEE);
    m.cpu.interrupt(5, true);
    EXPECT_EQ(m.spr(SPR_PICSR), 1u << 5);
    EXPECT_FALSE(m.cpu.is_interrupt_pending());
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), 0x104);

    // neither do unmasked interrupts while interrupts are disabled
    m.set_sr_bits(SR_IEE, false);
    m.set_spr(SPR_PICMR, 1u << 5);
    EXPECT_EQ(m.spr(SPR_PICMR), (1u << 5) | OR1KISS_PIC_NMI);
    EXPECT_TRUE(m.cpu.is_interrupt_pending());
    EXPECT_TRUE(m.cpu.is_interrupt_pending(5));
    EXPECT_FALSE(m.cpu.is_interrupt_pending(6));
    EXPECT_TRUE(m.cpu.is_exception_pending());
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), 0x108);

    m.set_sr_bits(SR_IEE);
    EXPECT_TRUE(m.cpu.is_ext_irq_enabled());
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_EXTERNAL + 4);
    EXPECT_EQ(m.spr(SPR_EPCR), 0x108);
    EXPECT_EQ(m.spr(SPR_ESR), SR_FO | SR_SM | SR_IEE);
    EXPECT_FALSE(m.cpu.is_ext_irq_enabled());

    // level triggered interrupts follow their interrupt line
    m.cpu.interrupt(5, false);
    EXPECT_EQ(m.spr(SPR_PICSR), 0);
    EXPECT_FALSE(m.cpu.is_interrupt_pending());

    EXPECT_EQ(m.exec(insn::rfe()), STEP_OK);
    EXPECT_EQ(m.pc(), 0x108);
    EXPECT_TRUE(m.cpu.is_ext_irq_enabled());
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), 0x10c);
}

TEST_F(sys, interrupt_edge) {
    fill_nops(0x100, 8);
    fill_nops(VEC_EXTERNAL, 8);
    m.cpu.set_pic_edge();
    EXPECT_TRUE(m.cpu.is_pic_edge());
    EXPECT_FALSE(m.cpu.is_pic_level());

    m.set_spr(SPR_PICMR, 1u << 7);
    m.set_sr_bits(SR_IEE);
    m.cpu.interrupt(7, true);
    m.cpu.interrupt(7, false);

    // edge triggered interrupts stay pending until acknowledged
    EXPECT_EQ(m.spr(SPR_PICSR), 1u << 7);
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_EXTERNAL + 4);
    EXPECT_EQ(m.spr(SPR_EPCR), 0x100);
    EXPECT_EQ(m.spr(SPR_PICSR), 1u << 7);

    m.set_spr(SPR_PICSR, 1u << 7);
    EXPECT_EQ(m.spr(SPR_PICSR), 0);
}

TEST_F(sys, interrupt_non_maskable) {
    fill_nops(0x100, 8);
    fill_nops(VEC_EXTERNAL, 8);

    // interrupts 0 and 1 cannot be masked
    m.set_spr(SPR_PICMR, 0);
    EXPECT_EQ(m.spr(SPR_PICMR), (u32)OR1KISS_PIC_NMI);
    m.set_sr_bits(SR_IEE);
    m.cpu.interrupt(1, true);
    EXPECT_TRUE(m.cpu.is_interrupt_pending(1));
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_EXTERNAL + 4);
}

TEST_F(sys, tick_unit) {
    tick timer;
    EXPECT_FALSE(timer.enabled());
    EXPECT_FALSE(timer.irq_enabled());
    EXPECT_FALSE(timer.irq_pending());

    // disabled timer does not count
    timer.update(100);
    EXPECT_EQ(timer.get_ttcr(), 0);

    // restart mode
    timer.set_ttmr(TM_RS | TM_IE | 100);
    EXPECT_TRUE(timer.enabled());
    EXPECT_TRUE(timer.irq_enabled());
    EXPECT_EQ(timer.limit(), 100);
    EXPECT_EQ(timer.next_tick(), 100);
    timer.update(40);
    EXPECT_EQ(timer.current(), 40);
    EXPECT_EQ(timer.next_tick(), 60);
    EXPECT_FALSE(timer.irq_pending());
    timer.update(60);
    EXPECT_EQ(timer.current(), 0);
    EXPECT_TRUE(timer.irq_pending());
    timer.update(10);
    EXPECT_EQ(timer.current(), 10);

    // interrupt stays pending until cleared by software
    timer.set_ttmr(TM_RS | TM_IE | 100);
    EXPECT_FALSE(timer.irq_pending());

    // one-shot mode
    timer.set_ttcr(0);
    timer.set_ttmr(TM_OS | TM_IE | 50);
    timer.update(50);
    EXPECT_TRUE(timer.irq_pending());
    EXPECT_EQ(timer.current(), 50);
    timer.update(50);
    EXPECT_EQ(timer.current(), 50);

    // writing the counter starts the timer again
    timer.set_ttmr(TM_OS | TM_IE | 50);
    timer.set_ttcr(10);
    timer.update(39);
    EXPECT_FALSE(timer.irq_pending());
    timer.update(1);
    EXPECT_TRUE(timer.irq_pending());

    // continuous mode
    timer.set_ttcr(0);
    timer.set_ttmr(TM_CT | TM_IE | 20);
    timer.update(20);
    EXPECT_TRUE(timer.irq_pending());
    EXPECT_EQ(timer.current(), 20);
    timer.update(20);
    EXPECT_EQ(timer.current(), 40);
    EXPECT_EQ(timer.next_tick(), 0x10000000 - 40 + 20);

    // no interrupt without enable bit
    timer.set_ttcr(0);
    timer.set_ttmr(TM_RS | 20);
    timer.update(20);
    EXPECT_FALSE(timer.irq_pending());
    EXPECT_EQ(timer.current(), 0);
}

TEST_F(sys, tick_interrupt) {
    fill_nops(0x100, 32);
    fill_nops(VEC_TICK, 8);

    m.set_spr(SPR_TTMR, TM_RS | TM_IE | 10);
    m.set_sr_bits(SR_TEE);
    EXPECT_TRUE(m.cpu.is_tick_irq_enabled());
    EXPECT_EQ(m.spr(SPR_TTMR), TM_RS | TM_IE | 10);

    EXPECT_EQ(m.step(9), STEP_OK);
    EXPECT_EQ(m.pc(), 0x100 + 9 * 4);
    EXPECT_EQ(m.spr(SPR_TTCR), 9);
    EXPECT_FALSE(m.spr(SPR_TTMR) & TM_IP);

    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_TICK);
    EXPECT_EQ(m.spr(SPR_EPCR), 0x100 + 10 * 4);
    EXPECT_EQ(m.spr(SPR_TTCR), 0);
    EXPECT_TRUE(m.spr(SPR_TTMR) & TM_IP);
    EXPECT_FALSE(m.cpu.is_tick_irq_enabled());
    EXPECT_TRUE(m.cpu.is_exception_pending());

    // acknowledge interrupt and return
    m.set_spr(SPR_TTMR, TM_RS | TM_IE | 10);
    EXPECT_EQ(m.exec(insn::rfe()), STEP_OK);
    EXPECT_EQ(m.pc(), 0x100 + 10 * 4);
    EXPECT_TRUE(m.cpu.is_tick_irq_enabled());
}

TEST_F(sys, tick_quantum) {
    // timer must interrupt long running quantums at the right time
    fill_nops(0x2000, 1000);
    m.load({ insn::nop(NOP_EXIT) }, VEC_TICK);
    m.set_spr(SPR_NPC, 0x2000);
    m.set_spr(SPR_TTMR, TM_OS | TM_IE | 500);
    m.set_sr_bits(SR_TEE);

    internal::CaptureStdout();
    EXPECT_EQ(m.cpu.run(), STEP_EXIT);
    internal::GetCapturedStdout();
    EXPECT_EQ(m.spr(SPR_EPCR), 0x2000 + 500 * 4);
    EXPECT_EQ(m.cpu.get_num_cycles(), 500);
    EXPECT_EQ(m.cpu.get_num_instructions(), 500);
}

TEST_F(sys, doze) {
    // dozing skips ahead in time until the next timer interrupt
    fill_nops(0x100, 16);
    m.load({ insn::nop(NOP_EXIT) }, VEC_TICK);
    m.cpu.allow_sleep(true);
    EXPECT_TRUE(m.cpu.is_sleep_allowed());
    EXPECT_FALSE(m.cpu.is_sleeping());

    m.set_spr(SPR_TTMR, TM_OS | TM_IE | 100000);
    m.set_sr_bits(SR_TEE);
    m.gpr(4) = PMR_DME;
    m.load({ insn::mtspr(0, 4, SPR_PMR) }, 0x108);

    internal::CaptureStdout();
    EXPECT_EQ(m.cpu.run(), STEP_EXIT);
    internal::GetCapturedStdout();
    EXPECT_EQ(m.spr(SPR_EPCR), 0x10c);
    EXPECT_EQ(m.cpu.get_num_instructions(), 3);
    EXPECT_EQ(m.cpu.get_num_cycles(), 100000);
    EXPECT_EQ(m.cpu.get_num_sleep_cycles(), 100000 - 3);
    EXPECT_FALSE(m.spr(SPR_PMR) & PMR_DME);

    m.cpu.reset_sleep_cycles();
    EXPECT_EQ(m.cpu.get_num_sleep_cycles(), 0);
}

class mmu_test : public Test
{
public:
    test_env env;
    mmu tlb;

    mmu_test():
        env(),
        tlb(MMUCFG_NTS64 | MMUCFG_NTW2 | MMUCFG_CRI | MMUCFG_TEIRI, &env) {}

    request read_request(u32 addr, bool super = true) {
        request req;
        req.set_dmem();
        req.set_read();
        req.set_supervisor(super);
        req.addr = addr;
        return req;
    }

    request write_request(u32 addr, bool super = true) {
        request req = read_request(addr, super);
        req.set_write();
        return req;
    }
};

TEST_F(mmu_test, config) {
    EXPECT_EQ(tlb.get_num_sets(), 64);
    EXPECT_EQ(tlb.get_num_ways(), 2);
    EXPECT_EQ(tlb.get_cfgr(),
              MMUCFG_NTS64 | MMUCFG_NTW2 | MMUCFG_CRI | MMUCFG_TEIRI);

    tlb.set_pr(0x1234);
    EXPECT_EQ(tlb.get_pr(), 0x1234);

    // hardware reload needs a way to access memory
    EXPECT_THROW(mmu(MMUCFG_HTR, NULL), or1kiss::exception);
}

TEST_F(mmu_test, tlb_registers) {
    tlb.set_tlb(OR1KISS_TLB_MR(1, 5), 0x1234);
    EXPECT_EQ(tlb.get_tlb(OR1KISS_TLB_MR(1, 5)), 0x1234);
    tlb.set_tlb(OR1KISS_TLB_TR(1, 5), 0x5678);
    EXPECT_EQ(tlb.get_tlb(OR1KISS_TLB_TR(1, 5)), 0x5678);

    // sets and ways beyond the configuration do not exist
    tlb.set_tlb(OR1KISS_TLB_MR(2, 5), 0x1234);
    EXPECT_EQ(tlb.get_tlb(OR1KISS_TLB_MR(2, 5)), 0);
    tlb.set_tlb(OR1KISS_TLB_MR(0, 64), 0x1234);
    EXPECT_EQ(tlb.get_tlb(OR1KISS_TLB_MR(0, 64)), 0);

    tlb.flush_tlb();
    EXPECT_EQ(tlb.get_tlb(OR1KISS_TLB_MR(1, 5)), 0);
    EXPECT_EQ(tlb.get_tlb(OR1KISS_TLB_TR(1, 5)), 0);
}

TEST_F(mmu_test, translate) {
    request req = read_request(0x00402abc);
    EXPECT_EQ(tlb.translate(req), MMU_TLB_MISS);

    // map virtual page 0x00402000 to physical page 0x0000a000
    u32 set = OR1KISS_PAGE_NUMBER(0x00402000) & 63;
    tlb.set_tlb(OR1KISS_TLB_MR(0, set), 0x00402000 | MMUM_V);
    tlb.set_tlb(OR1KISS_TLB_TR(0, set), 0x0000a000 | MMU_SRE | MMU_SWE);

    req = read_request(0x00402abc);
    EXPECT_EQ(tlb.translate(req), MMU_OKAY);
    EXPECT_EQ(req.addr, 0x0000aabc);
    EXPECT_TRUE(tlb.get_tlb(OR1KISS_TLB_TR(0, set)) & MMUPTE_A);
    EXPECT_FALSE(tlb.get_tlb(OR1KISS_TLB_TR(0, set)) & MMUPTE_D);

    req = write_request(0x00402004);
    EXPECT_EQ(tlb.translate(req), MMU_OKAY);
    EXPECT_EQ(req.addr, 0x0000a004);
    EXPECT_TRUE(tlb.get_tlb(OR1KISS_TLB_TR(0, set)) & MMUPTE_D);

    // other pages that map to the same set must not match
    req = read_request(0x00482abc);
    EXPECT_EQ(tlb.translate(req), MMU_TLB_MISS);

    // user mode has not been granted access
    req = read_request(0x00402abc, false);
    EXPECT_EQ(tlb.translate(req), MMU_PAGE_FAULT);
    req = write_request(0x00402abc, false);
    EXPECT_EQ(tlb.translate(req), MMU_PAGE_FAULT);

    // debug accesses ignore page protection
    req = read_request(0x00402abc, false);
    req.set_debug();
    EXPECT_EQ(tlb.translate(req), MMU_OKAY);
    EXPECT_EQ(req.addr, 0x0000aabc);

    tlb.flush_tlb_entry(0x00402abc);
    req = read_request(0x00402abc);
    EXPECT_EQ(tlb.translate(req), MMU_TLB_MISS);
}

TEST_F(mmu_test, page_attributes) {
    u32 set = OR1KISS_PAGE_NUMBER(0x00004000) & 63;
    tlb.set_tlb(OR1KISS_TLB_MR(1, set), 0x00004000 | MMUM_V);
    tlb.set_tlb(OR1KISS_TLB_TR(1, set),
                0x00006000 | MMU_SRE | MMUPTE_CI | MMUPTE_WOM);

    request req = read_request(0x00004010);
    EXPECT_EQ(tlb.translate(req), MMU_OKAY);
    EXPECT_EQ(req.addr, 0x00006010);
    EXPECT_TRUE(req.is_cache_inhibit());
    EXPECT_TRUE(req.is_weakly_ordered());
    EXPECT_FALSE(req.is_cache_coherent());
    EXPECT_FALSE(req.is_cache_writeback());

    // page is read only
    req = write_request(0x00004010);
    EXPECT_EQ(tlb.translate(req), MMU_PAGE_FAULT);
}

TEST_F(mmu_test, flush_via_control_register) {
    u32 set = OR1KISS_PAGE_NUMBER(0x00004000) & 63;
    tlb.set_tlb(OR1KISS_TLB_MR(0, set), 0x00004000 | MMUM_V);
    tlb.set_tlb(OR1KISS_TLB_TR(0, set), 0x00006000 | MMU_SRE);

    tlb.set_cr(0x00010000 | MMUCR_DTF);
    EXPECT_EQ(tlb.get_cr(), 0x00010000);
    EXPECT_EQ(tlb.get_tlb(OR1KISS_TLB_MR(0, set)), 0);
}

TEST(mmu_reload, table_walk) {
    // with hardware reload the mmu fetches missing entries from page tables
    test_env env;
    mmu tlb(MMUCFG_NTS64 | MMUCFG_NTW2 | MMUCFG_CRI | MMUCFG_HTR, &env);

    request req;
    req.set_dmem();
    req.set_read();
    req.set_supervisor();
    req.addr = 0x01006abc;

    // no page directory configured
    EXPECT_EQ(tlb.translate(req), MMU_TLB_MISS);

    const u32 pgd = 0x4000;
    const u32 pte = 0x6000;
    tlb.set_cr(pgd);
    EXPECT_EQ(tlb.translate(req), MMU_TLB_MISS);

    // level 1 index is bits 31..24, level 2 index is bits 23..13
    env.write32(pgd + (0x01 << 2), pte);
    EXPECT_EQ(tlb.translate(req), MMU_TLB_MISS);
    env.write32(pte + (0x003 << 2), 0x0000c000 | MMU_SRE | MMU_URE);

    EXPECT_EQ(tlb.translate(req), MMU_OKAY);
    EXPECT_EQ(req.addr, 0x0000cabc);

    // entry must have been put into the tlb
    u32 set = OR1KISS_PAGE_NUMBER(0x01006000) & 63;
    EXPECT_EQ(tlb.get_tlb(OR1KISS_TLB_MR(0, set)), 0x01006000 | MMUM_V);
    EXPECT_EQ(OR1KISS_PAGE_ALIGN(tlb.get_tlb(OR1KISS_TLB_TR(0, set))),
              0x0000c000);

    // write access has not been granted
    req.addr = 0x01006abc;
    req.set_write();
    EXPECT_EQ(tlb.translate(req), MMU_PAGE_FAULT);
}

TEST_F(sys, mmu_data) {
    // software managed tlb: miss, refill, retry
    m.set_spr(SPR_DTLBW0MR + 2, 0x00004000 | MMUM_V);
    m.set_spr(SPR_DTLBW0TR + 2, 0x00002000 | MMU_SRE);
    EXPECT_EQ(m.spr(SPR_DTLBW0MR + 2), 0x00004000 | MMUM_V);
    m.env.write32(0x2010, 0xcafebabe);
    m.env.write32(0x4010, 0x11111111);

    m.gpr(4) = 0x4000;
    EXPECT_EQ(m.exec(insn::lwz(5, 4, 0x10)), STEP_OK);
    EXPECT_EQ(m.gpr(5), 0x11111111); // mmu still disabled

    m.set_sr_bits(SR_DME);
    EXPECT_TRUE(m.cpu.is_dmmu_active());
    EXPECT_EQ(m.exec(insn::lwz(5, 4, 0x10)), STEP_OK);
    EXPECT_EQ(m.gpr(5), 0xcafebabe);

    // writing is not allowed
    u32 pc = m.pc();
    EXPECT_EQ(m.exec(insn::sw(4, 5, 0x14)), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_DATA_PAGE_FAULT);
    EXPECT_EQ(m.spr(SPR_EPCR), pc);
    EXPECT_EQ(m.spr(SPR_EEAR), 0x4014);
    EXPECT_TRUE(m.spr(SPR_ESR) & SR_DME);
    EXPECT_FALSE(m.cpu.is_dmmu_active());

    // unmapped page
    m.set_sr_bits(SR_DME);
    m.gpr(4) = 0x8000;
    EXPECT_EQ(m.exec(insn::lwz(5, 4, 0)), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_DTLB_MISS);
    EXPECT_EQ(m.spr(SPR_EEAR), 0x8000);

    // invalidating the entry
    m.set_sr_bits(SR_DME);
    m.set_spr(SPR_DTLBEIR, 0x4000);
    m.gpr(4) = 0x4000;
    EXPECT_EQ(m.exec(insn::lwz(5, 4, 0x10)), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_DTLB_MISS);
    EXPECT_EQ(m.spr(SPR_EEAR), 0x4010);
}

TEST_F(sys, mmu_insn) {
    // code is located at 0x2000, but mapped to 0x6000
    m.load({ insn::addi(3, 0, 7), insn::nop(), insn::nop() }, 0x2000);
    m.set_spr(SPR_ITLBW0MR + 3, 0x00006000 | MMUM_V);
    m.set_spr(SPR_ITLBW0TR + 3, 0x00002000 | MMU_SXE);
    m.set_spr(SPR_NPC, 0x6000);
    m.set_sr_bits(SR_IME);
    EXPECT_TRUE(m.cpu.is_immu_active());

    EXPECT_EQ(m.step(2), STEP_OK);
    EXPECT_EQ(m.pc(), 0x6008);
    EXPECT_EQ(m.gpr(3), 7);

    // user mode is not allowed to execute this page
    m.set_spr(SPR_NPC, 0x6000);
    m.set_sr_bits(SR_SM, false);
    m.set_spr(SPR_NPC, 0x8000); // not mapped
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_ITLB_MISS);
    EXPECT_EQ(m.spr(SPR_EEAR), 0x8000);

    m.set_sr_bits(SR_IME);
    m.set_sr_bits(SR_SM, false);
    m.set_spr(SPR_NPC, 0x6000);
    EXPECT_EQ(m.step(), STEP_OK);
    EXPECT_EQ(m.pc(), VEC_INSN_PAGE_FAULT);
    EXPECT_EQ(m.spr(SPR_EEAR), 0x6000);
    EXPECT_EQ(m.spr(SPR_EPCR), 0x6000);
}

TEST(env, endianess) {
    test_env env(0x1000, false);
    EXPECT_EQ(env.get_system_endian(), ENDIAN_BIG);

    // values are passed in host endian and stored in system endian
    EXPECT_TRUE(env.write(0x100, (u32)0x12345678));
    EXPECT_EQ(env.read8(0x100), 0x12);
    EXPECT_EQ(env.read8(0x103), 0x78);
    EXPECT_TRUE(env.write(0x104, (u16)0xabcd));
    EXPECT_EQ(env.read8(0x104), 0xab);
    EXPECT_EQ(env.read8(0x105), 0xcd);
    EXPECT_TRUE(env.write(0x106, (u8)0xef));
    EXPECT_EQ(env.read8(0x106), 0xef);
    EXPECT_TRUE(env.write(0x108, (u64)0x1122334455667788ull));
    EXPECT_EQ(env.read32(0x108), 0x11223344);
    EXPECT_EQ(env.read32(0x10c), 0x55667788);

    u8 val8 = 0;
    u16 val16 = 0;
    u32 val32 = 0;
    u64 val64 = 0;
    EXPECT_TRUE(env.read(0x100, val32));
    EXPECT_EQ(val32, 0x12345678);
    EXPECT_TRUE(env.read(0x104, val16));
    EXPECT_EQ(val16, 0xabcd);
    EXPECT_TRUE(env.read(0x106, val8));
    EXPECT_EQ(val8, 0xef);
    EXPECT_TRUE(env.read(0x108, val64));
    EXPECT_EQ(val64, 0x1122334455667788ull);
    EXPECT_TRUE(env.read_dbg(0x100, val32));
    EXPECT_TRUE(env.write_dbg(0x100, val32));

    // the value passed by the caller must not be modified
    const u32 data = 0xa1b2c3d4;
    EXPECT_TRUE(env.write(0x200, data));
    EXPECT_EQ(data, 0xa1b2c3d4);

    EXPECT_FALSE(env.read(0x1000, val32));
    EXPECT_FALSE(env.write(0x1000, val32));
}

TEST(env, direct_memory) {
    test_env env(0x1000, false);
    EXPECT_EQ(env.get_data_ptr(0x100), nullptr);
    EXPECT_EQ(env.get_insn_ptr(0x100), nullptr);

    env.set_data_ptr(env.data() + 0x400, 0x400, 0x7ff);
    EXPECT_EQ(env.get_data_ptr(0x3ff), nullptr);
    EXPECT_EQ(env.get_data_ptr(0x400), env.data() + 0x400);
    EXPECT_EQ(env.get_data_ptr(0x7ff), env.data() + 0x7ff);
    EXPECT_EQ(env.get_data_ptr(0x800), nullptr);
    EXPECT_EQ(env.get_insn_ptr(0x400), nullptr);

    env.set_insn_ptr(env.data(), 0x000, 0x3ff);
    EXPECT_EQ(env.get_insn_ptr(0x3ff), env.data() + 0x3ff);
    EXPECT_EQ(env.get_insn_ptr(0x400), nullptr);

    // accesses within the range bypass transactions
    EXPECT_TRUE(env.write(0x400, (u32)0x12345678));
    EXPECT_EQ(env.num_transactions, 0);
    EXPECT_EQ(env.read32(0x400), 0x12345678);
    EXPECT_TRUE(env.write(0x800, (u32)0x12345678));
    EXPECT_EQ(env.num_transactions, 1);

    EXPECT_THROW(env.set_data_ptr(env.data(), 0x100, 0x0ff),
                 or1kiss::exception);
    EXPECT_THROW(env.set_insn_ptr(env.data(), 0x100, 0x0ff),
                 or1kiss::exception);
}

TEST(env, request) {
    request req;
    EXPECT_TRUE(req.is_write());
    EXPECT_TRUE(req.is_dmem());
    EXPECT_FALSE(req.is_exclusive());
    EXPECT_FALSE(req.is_supervisor());
    EXPECT_FALSE(req.is_debug());
    EXPECT_EQ(req.get_endian(), host_endian());

    req.set_read();
    req.set_imem();
    req.set_exclusive();
    req.set_supervisor();
    req.set_debug();
    req.set_big_endian();
    EXPECT_TRUE(req.is_read());
    EXPECT_TRUE(req.is_imem());
    EXPECT_TRUE(req.is_exclusive());
    EXPECT_TRUE(req.is_supervisor());
    EXPECT_TRUE(req.is_debug());
    EXPECT_TRUE(req.is_big_endian());

    u32 data = 0;
    req.set_addr_and_data(0x1002, data);
    EXPECT_EQ(req.addr, 0x1002);
    EXPECT_EQ(req.data, &data);
    EXPECT_EQ(req.size, 4);
    EXPECT_FALSE(req.is_aligned());

    request copy(req);
    EXPECT_TRUE(copy.is_read());
    EXPECT_TRUE(copy.is_imem());
    EXPECT_TRUE(copy.is_big_endian());
    EXPECT_EQ(copy.addr, 0x1002);
    EXPECT_EQ(copy.size, 4);

    u16 half = 0;
    req.set_data(0x1002, &half);
    EXPECT_EQ(req.size, 2);
    EXPECT_TRUE(req.is_aligned());
    req.set_little_endian();
    EXPECT_TRUE(req.is_little_endian());
}

TEST(bitops, helpers) {
    EXPECT_TRUE(is_aligned(0x1000, 4));
    EXPECT_FALSE(is_aligned(0x1002, 4));
    EXPECT_TRUE(is_aligned(0x1002, 2));
    EXPECT_FALSE(is_aligned(0x1001, 2));
    EXPECT_TRUE(is_aligned(0x1001, 1));
    EXPECT_TRUE(is_aligned(0x1004, 8));

    EXPECT_EQ(mask32(7, 0), 0x000000ff);
    EXPECT_EQ(mask32(31, 24), 0xff000000);
    EXPECT_EQ(mask32(31, 0), 0xffffffff);
    EXPECT_EQ(mask32(4, 4), 0x00000010);

    EXPECT_EQ(bits32(0xab, 7, 4), 0xa);
    EXPECT_EQ(bits32(0x12345678, 31, 0), 0x12345678);
    EXPECT_EQ(bits32(0x12345678, 15, 8), 0x56);
    EXPECT_EQ(bit32(0x80000000, 31), 1);
    EXPECT_EQ(bit32(0x80000000, 30), 0);

    EXPECT_EQ(sign_extend32(0x80, 7), 0xffffff80);
    EXPECT_EQ(sign_extend32(0x7f, 7), 0x0000007f);
    EXPECT_EQ(sign_extend32(0x8000, 15), 0xffff8000);
    EXPECT_EQ(sign_extend32(0x12345678, 31), 0x12345678);

    EXPECT_EQ(ffs32(0), 0);
    EXPECT_EQ(ffs32(0x10), 5);
    EXPECT_EQ(fls32(0), 0);
    EXPECT_EQ(fls32(0x10), 5);
    EXPECT_EQ(fls32(0xffffffff), 32);

    EXPECT_EQ(byte_swap<u16>(0x1234), 0x3412);
    EXPECT_EQ(byte_swap<u32>(0x12345678), 0x78563412);
    EXPECT_EQ(byte_swap<u64>(0x1122334455667788ull), 0x8877665544332211ull);
}

TEST(utils, strings) {
    EXPECT_EQ(stl_make_str("%s-%d-%04x", "abc", 42, 0xff), "abc-42-00ff");

    std::vector<int> v = { 1, 2, 3, 2, 1 };
    EXPECT_TRUE(stl_contains(v, 3));
    EXPECT_FALSE(stl_contains(v, 4));
    stl_remove_erase(v, 2);
    EXPECT_THAT(v, ElementsAre(1, 3, 1));
    stl_remove_erase_if(v, [](int i) { return i == 1; });
    EXPECT_THAT(v, ElementsAre(3));
}

TEST(utils, exception) {
    try {
        OR1KISS_ERROR("something failed: %d", 42);
        FAIL() << "exception expected";
    } catch (or1kiss::exception& ex) {
        EXPECT_STREQ(ex.get_msg(), "something failed: 42");
        EXPECT_THAT(ex.get_file_name(), EndsWith("system.cpp"));
        EXPECT_GT(ex.get_line_number(), 0);
        EXPECT_EQ(ex.get_exit_code(), EXIT_FAILURE);
        EXPECT_THAT(ex.what(), HasSubstr("something failed: 42"));

        or1kiss::exception copy(ex); // NOLINT: copying is intended
        EXPECT_STREQ(copy.get_msg(), ex.get_msg());
        EXPECT_STREQ(copy.what(), ex.what());
    }
}
