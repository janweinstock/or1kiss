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

struct insn_info {
    u32 insn;
    opcode op;
    const char* text;
};

// instruction words have been generated using the binutils assembler
static const insn_info g_insns[] = {
    { 0x15000000, ORBIS32_NOP, "l.nop   0" },
    { 0x15000001, ORBIS32_NOP, "l.nop   0x1" },
    { 0xb4640011, ORBIS32_MFSPR, "l.mfspr r3,r4,0x11" },
    { 0xc0242811, ORBIS32_MTSPR, "l.mtspr r4,r5,0x811" },
    { 0x18601234, ORBIS32_MOVHI, "l.movhi r3,0x1234" },
    { 0x00000010, ORBIS32_J, "l.j     0x10" },
    { 0x07fffff0, ORBIS32_JAL, "l.jal   -16" },
    { 0x44004800, ORBIS32_JR, "l.jr    r9" },
    { 0x48003800, ORBIS32_JALR, "l.jalr  r7" },
    { 0x10000008, ORBIS32_BF, "l.bf    0x8" },
    { 0x0ffffffe, ORBIS32_BNF, "l.bnf   -2" },
    { 0x6c650004, ORBIS32_LWA, "l.lwa   r3,0x4(r5)" },
    { 0x8465fffc, ORBIS32_LWZ, "l.lwz   r3,-4(r5)" },
    { 0x88650008, ORBIS32_LWS, "l.lws   r3,0x8(r5)" },
    { 0x94650002, ORBIS32_LHZ, "l.lhz   r3,0x2(r5)" },
    { 0x9865fffe, ORBIS32_LHS, "l.lhs   r3,-2(r5)" },
    { 0x8c650001, ORBIS32_LBZ, "l.lbz   r3,0x1(r5)" },
    { 0x9065ffff, ORBIS32_LBS, "l.lbs   r3,-1(r5)" },
    { 0xcc053004, ORBIS32_SWA, "l.swa   0x4(r5),r6" },
    { 0xd7e53000, ORBIS32_SW, "l.sw    -2048(r5),r6" },
    { 0xdde537fe, ORBIS32_SH, "l.sh    0x7ffe(r5),r6" },
    { 0xdbe537ff, ORBIS32_SB, "l.sb    -1(r5),r6" },
    { 0xe064004d, ORBIS32_EXTWZ, "l.extwz r3,r4" },
    { 0xe064000d, ORBIS32_EXTWS, "l.extws r3,r4" },
    { 0xe064008c, ORBIS32_EXTHZ, "l.exthz r3,r4" },
    { 0xe064000c, ORBIS32_EXTHS, "l.exths r3,r4" },
    { 0xe06400cc, ORBIS32_EXTBZ, "l.extbz r3,r4" },
    { 0xe064004c, ORBIS32_EXTBS, "l.extbs r3,r4" },
    { 0xe0642800, ORBIS32_ADD, "l.add   r3,r4,r5" },
    { 0xe0642801, ORBIS32_ADDC, "l.addc  r3,r4,r5" },
    { 0xe0642802, ORBIS32_SUB, "l.sub   r3,r4,r5" },
    { 0xe0642803, ORBIS32_AND, "l.and   r3,r4,r5" },
    { 0xe0642804, ORBIS32_OR, "l.or    r3,r4,r5" },
    { 0xe0642805, ORBIS32_XOR, "l.xor   r3,r4,r5" },
    { 0xe064280e, ORBIS32_CMOV, "l.cmov  r3,r4,r5" },
    { 0xe064000f, ORBIS32_FF1, "l.ff1   r3,r4" },
    { 0xe064010f, ORBIS32_FL1, "l.fl1   r3,r4" },
    { 0xe0642808, ORBIS32_SLL, "l.sll   r3,r4,r5" },
    { 0xe0642848, ORBIS32_SRL, "l.srl   r3,r4,r5" },
    { 0xe0642888, ORBIS32_SRA, "l.sra   r3,r4,r5" },
    { 0xe06428c8, ORBIS32_ROR, "l.ror   r3,r4,r5" },
    { 0xe0642b06, ORBIS32_MUL, "l.mul   r3,r4,r5" },
    { 0xe0642b0b, ORBIS32_MULU, "l.mulu  r3,r4,r5" },
    { 0xe0042b07, ORBIS32_MULD, "l.muld  r4,r5" },
    { 0xe0042b0d, ORBIS32_MULDU, "l.muldu r4,r5" },
    { 0xe0642b09, ORBIS32_DIV, "l.div   r3,r4,r5" },
    { 0xe0642b0a, ORBIS32_DIVU, "l.divu  r3,r4,r5" },
    { 0x9c64ffff, ORBIS32_ADDI, "l.addi  r3,r4,-1" },
    { 0xa0640064, ORBIS32_ADDIC, "l.addic r3,r4,0x64" },
    { 0xa464ffff, ORBIS32_ANDI, "l.andi  r3,r4,0xffff" },
    { 0xa8648000, ORBIS32_ORI, "l.ori   r3,r4,0x8000" },
    { 0xac64ffff, ORBIS32_XORI, "l.xori  r3,r4,-1" },
    { 0xb064fffd, ORBIS32_MULI, "l.muli  r3,r4,-3" },
    { 0xb864001f, ORBIS32_SLLI, "l.slli  r3,r4,0x1f" },
    { 0xb8640041, ORBIS32_SRLI, "l.srli  r3,r4,0x1" },
    { 0xb8640084, ORBIS32_SRAI, "l.srai  r3,r4,0x4" },
    { 0xb86400c8, ORBIS32_RORI, "l.rori  r3,r4,0x8" },
    { 0xe4042800, ORBIS32_SFEQ, "l.sfeq  r4,r5" },
    { 0xe4242800, ORBIS32_SFNE, "l.sfne  r4,r5" },
    { 0xe4442800, ORBIS32_SFGTU, "l.sfgtu r4,r5" },
    { 0xe4642800, ORBIS32_SFGEU, "l.sfgeu r4,r5" },
    { 0xe4842800, ORBIS32_SFLTU, "l.sfltu r4,r5" },
    { 0xe4a42800, ORBIS32_SFLEU, "l.sfleu r4,r5" },
    { 0xe5442800, ORBIS32_SFGTS, "l.sfgts r4,r5" },
    { 0xe5642800, ORBIS32_SFGES, "l.sfges r4,r5" },
    { 0xe5842800, ORBIS32_SFLTS, "l.sflts r4,r5" },
    { 0xe5a42800, ORBIS32_SFLES, "l.sfles r4,r5" },
    { 0xbc04ffff, ORBIS32_SFEQI, "l.sfeqi r4,-1" },
    { 0xbc240001, ORBIS32_SFNEI, "l.sfnei r4,0x1" },
    { 0xbc440002, ORBIS32_SFGTUI, "l.sfgtui r4,0x2" },
    { 0xbc640003, ORBIS32_SFGEUI, "l.sfgeui r4,0x3" },
    { 0xbc840004, ORBIS32_SFLTUI, "l.sfltui r4,0x4" },
    { 0xbca40005, ORBIS32_SFLEUI, "l.sfleui r4,0x5" },
    { 0xbd44fffa, ORBIS32_SFGTSI, "l.sfgtsi r4,-6" },
    { 0xbd640007, ORBIS32_SFGESI, "l.sfgesi r4,0x7" },
    { 0xbd84fff8, ORBIS32_SFLTSI, "l.sfltsi r4,-8" },
    { 0xbda40009, ORBIS32_SFLESI, "l.sflesi r4,0x9" },
    { 0xc4042801, ORBIS32_MAC, "l.mac   r4,r5" },
    { 0xc4042803, ORBIS32_MACU, "l.macu  r4,r5" },
    { 0xc4042802, ORBIS32_MSB, "l.msb   r4,r5" },
    { 0xc4042804, ORBIS32_MSBU, "l.msbu  r4,r5" },
    { 0x4c04fffb, ORBIS32_MACI, "l.maci  r4,-5" },
    { 0x18610000, ORBIS32_MACRC, "l.macrc r3" },
    { 0x20000001, ORBIS32_SYS, "l.sys   0x1" },
    { 0x21000002, ORBIS32_TRAP, "l.trap  0x2" },
    { 0x22000000, ORBIS32_MSYNC, "l.msync" },
    { 0x22800000, ORBIS32_PSYNC, "l.psync" },
    { 0x23000000, ORBIS32_CSYNC, "l.csync" },
    { 0x24000000, ORBIS32_RFE, "l.rfe" },
    { 0xc8642800, ORFPX32_ADD, "lf.add.s r3,r4,r5" },
    { 0xc8642801, ORFPX32_SUB, "lf.sub.s r3,r4,r5" },
    { 0xc8642802, ORFPX32_MUL, "lf.mul.s r3,r4,r5" },
    { 0xc8642803, ORFPX32_DIV, "lf.div.s r3,r4,r5" },
    { 0xc8640004, ORFPX32_ITOF, "lf.itof.s r3,r4" },
    { 0xc8640005, ORFPX32_FTOI, "lf.ftoi.s r3,r4" },
    { 0xc8642806, ORFPX32_REM, "lf.rem.s r3,r4,r5" },
    { 0xc8642807, ORFPX32_MADD, "lf.madd.s r3,r4,r5" },
    { 0xc8042808, ORFPX32_SFEQ, "lf.sfeq.s r4,r5" },
    { 0xc8042809, ORFPX32_SFNE, "lf.sfne.s r4,r5" },
    { 0xc804280a, ORFPX32_SFGT, "lf.sfgt.s r4,r5" },
    { 0xc804280b, ORFPX32_SFGE, "lf.sfge.s r4,r5" },
    { 0xc804280c, ORFPX32_SFLT, "lf.sflt.s r4,r5" },
    { 0xc804280d, ORFPX32_SFLE, "lf.sfle.s r4,r5" },
    { 0xca12a010, ORFPX64_ADD, "lf.add.d r16,r17,r18,r19,r20,r21" },
    { 0xca14c711, ORFPX64_SUB, "lf.sub.d r16,r18,r20,r22,r24,r26" },
    { 0xca12a012, ORFPX64_MUL, "lf.mul.d r16,r17,r18,r19,r20,r21" },
    { 0xca388f13, ORFPX64_DIV, "lf.div.d r17,r19,r24,r26,r17,r19" },
    { 0xcb110614, ORFPX64_ITOF, "lf.itof.d r24,r26,r17,r19" },
    { 0xca310615, ORFPX64_FTOI, "lf.ftoi.d r17,r19,r17,r19" },
    { 0xc8109018, ORFPX64_SFEQ, "lf.sfeq.d r16,r17,r18,r19" },
    { 0xc8109019, ORFPX64_SFNE, "lf.sfne.d r16,r17,r18,r19" },
    { 0xc8158b1a, ORFPX64_SFGT, "lf.sfgt.d r21,r23,r17,r19" },
    { 0xc810901b, ORFPX64_SFGE, "lf.sfge.d r16,r17,r18,r19" },
    { 0xc811ab1c, ORFPX64_SFLT, "lf.sflt.d r17,r19,r21,r23" },
    { 0xc810901d, ORFPX64_SFLE, "lf.sfle.d r16,r17,r18,r19" },
};

TEST(decode, opcodes) {
    for (const insn_info& info : g_insns)
        EXPECT_EQ(decode(info.insn), info.op) << info.text;
}

TEST(decode, invalid) {
    EXPECT_EQ(decode(0x80000000), INVALID_OPCODE); // reserved opcode 0x20
    EXPECT_EQ(decode(0xd0000000), INVALID_OPCODE); // reserved opcode 0x34
    EXPECT_EQ(decode(0xe0000006), INVALID_OPCODE); // l.mul without 0x300
    EXPECT_EQ(decode(0xe000030c), INVALID_OPCODE); // between l.mulu/l.muldu
    EXPECT_EQ(decode(0xc4000000), INVALID_OPCODE); // mac without function
    EXPECT_EQ(decode(0xc800000e), INVALID_OPCODE); // fpu function 0xe
    EXPECT_EQ(decode(0x18010001), INVALID_OPCODE); // malformed l.macrc
    EXPECT_EQ(disassemble(0x80000000), "invalid opcode");
}

TEST(decode, custom) {
    EXPECT_EQ(decode(0x70000000), ORBIS32_CUST1);
    EXPECT_EQ(decode(0x74000000), ORBIS32_CUST2);
    EXPECT_EQ(decode(0x78000000), ORBIS32_CUST3);
    EXPECT_EQ(decode(0x7c000000), ORBIS32_CUST4);
    EXPECT_EQ(decode(0xf0000000), ORBIS32_CUST5);
    EXPECT_EQ(decode(0xf4000000), ORBIS32_CUST6);
    EXPECT_EQ(decode(0xf8000000), ORBIS32_CUST7);
    EXPECT_EQ(decode(0xfc000000), ORBIS32_CUST8);
    EXPECT_EQ(decode(0xc80000d0), ORFPX32_CUST1);
    EXPECT_EQ(decode(0xc80000e0), ORFPX64_CUST1);
}

TEST(disasm, instructions) {
    for (const insn_info& info : g_insns)
        EXPECT_EQ(disassemble(info.insn), info.text);
}

TEST(disasm, stream) {
    std::stringstream ss;
    disassemble(ss, 0xe0642800);
    ss << " | ";
    disassemble(ss, 0x24000000);
    EXPECT_EQ(ss.str(), "l.add   r3,r4,r5 | l.rfe");
}

// make sure the instruction encoders used by the other tests are correct
TEST(decode, encoders) {
    EXPECT_EQ(insn::j(0x10), 0x00000010);
    EXPECT_EQ(insn::jal(-16), 0x07fffff0);
    EXPECT_EQ(insn::bf(8), 0x10000008);
    EXPECT_EQ(insn::bnf(-2), 0x0ffffffe);
    EXPECT_EQ(insn::rfe(), 0x24000000);
    EXPECT_EQ(insn::nop(0x0), 0x15000000);
    EXPECT_EQ(insn::nop(0x1), 0x15000001);
    EXPECT_EQ(insn::mfspr(3, 4, 0x11), 0xb4640011);
    EXPECT_EQ(insn::mtspr(4, 5, 0x811), 0xc0242811);
    EXPECT_EQ(insn::movhi(3, 0x1234), 0x18601234);
    EXPECT_EQ(insn::jr(9), 0x44004800);
    EXPECT_EQ(insn::jalr(7), 0x48003800);
    EXPECT_EQ(insn::lwa(3, 5, 4), 0x6c650004);
    EXPECT_EQ(insn::lwz(3, 5, -4), 0x8465fffc);
    EXPECT_EQ(insn::lws(3, 5, 8), 0x88650008);
    EXPECT_EQ(insn::lhz(3, 5, 2), 0x94650002);
    EXPECT_EQ(insn::lhs(3, 5, -2), 0x9865fffe);
    EXPECT_EQ(insn::lbz(3, 5, 1), 0x8c650001);
    EXPECT_EQ(insn::lbs(3, 5, -1), 0x9065ffff);
    EXPECT_EQ(insn::swa(5, 6, 4), 0xcc053004);
    EXPECT_EQ(insn::sw(5, 6, -2048), 0xd7e53000);
    EXPECT_EQ(insn::sh(5, 6, 32766), 0xdde537fe);
    EXPECT_EQ(insn::sb(5, 6, -1), 0xdbe537ff);
    EXPECT_EQ(insn::extwz(3, 4), 0xe064004d);
    EXPECT_EQ(insn::extws(3, 4), 0xe064000d);
    EXPECT_EQ(insn::exthz(3, 4), 0xe064008c);
    EXPECT_EQ(insn::exths(3, 4), 0xe064000c);
    EXPECT_EQ(insn::extbz(3, 4), 0xe06400cc);
    EXPECT_EQ(insn::extbs(3, 4), 0xe064004c);
    EXPECT_EQ(insn::add(3, 4, 5), 0xe0642800);
    EXPECT_EQ(insn::addc(3, 4, 5), 0xe0642801);
    EXPECT_EQ(insn::sub(3, 4, 5), 0xe0642802);
    EXPECT_EQ(insn::and_(3, 4, 5), 0xe0642803);
    EXPECT_EQ(insn::or_(3, 4, 5), 0xe0642804);
    EXPECT_EQ(insn::xor_(3, 4, 5), 0xe0642805);
    EXPECT_EQ(insn::cmov(3, 4, 5), 0xe064280e);
    EXPECT_EQ(insn::ff1(3, 4), 0xe064000f);
    EXPECT_EQ(insn::fl1(3, 4), 0xe064010f);
    EXPECT_EQ(insn::sll(3, 4, 5), 0xe0642808);
    EXPECT_EQ(insn::srl(3, 4, 5), 0xe0642848);
    EXPECT_EQ(insn::sra(3, 4, 5), 0xe0642888);
    EXPECT_EQ(insn::ror(3, 4, 5), 0xe06428c8);
    EXPECT_EQ(insn::mul(3, 4, 5), 0xe0642b06);
    EXPECT_EQ(insn::mulu(3, 4, 5), 0xe0642b0b);
    EXPECT_EQ(insn::muld(4, 5), 0xe0042b07);
    EXPECT_EQ(insn::muldu(4, 5), 0xe0042b0d);
    EXPECT_EQ(insn::div(3, 4, 5), 0xe0642b09);
    EXPECT_EQ(insn::divu(3, 4, 5), 0xe0642b0a);
    EXPECT_EQ(insn::addi(3, 4, -1), 0x9c64ffff);
    EXPECT_EQ(insn::addic(3, 4, 100), 0xa0640064);
    EXPECT_EQ(insn::andi(3, 4, 0xffff), 0xa464ffff);
    EXPECT_EQ(insn::ori(3, 4, 0x8000), 0xa8648000);
    EXPECT_EQ(insn::xori(3, 4, -1), 0xac64ffff);
    EXPECT_EQ(insn::muli(3, 4, -3), 0xb064fffd);
    EXPECT_EQ(insn::slli(3, 4, 0x1f), 0xb864001f);
    EXPECT_EQ(insn::srli(3, 4, 0x1), 0xb8640041);
    EXPECT_EQ(insn::srai(3, 4, 0x4), 0xb8640084);
    EXPECT_EQ(insn::rori(3, 4, 0x8), 0xb86400c8);
    EXPECT_EQ(insn::sf(insn::EQ, 4, 5), 0xe4042800);
    EXPECT_EQ(insn::sf(insn::NE, 4, 5), 0xe4242800);
    EXPECT_EQ(insn::sf(insn::GTU, 4, 5), 0xe4442800);
    EXPECT_EQ(insn::sf(insn::GEU, 4, 5), 0xe4642800);
    EXPECT_EQ(insn::sf(insn::LTU, 4, 5), 0xe4842800);
    EXPECT_EQ(insn::sf(insn::LEU, 4, 5), 0xe4a42800);
    EXPECT_EQ(insn::sf(insn::GTS, 4, 5), 0xe5442800);
    EXPECT_EQ(insn::sf(insn::GES, 4, 5), 0xe5642800);
    EXPECT_EQ(insn::sf(insn::LTS, 4, 5), 0xe5842800);
    EXPECT_EQ(insn::sf(insn::LES, 4, 5), 0xe5a42800);
    EXPECT_EQ(insn::sfi(insn::EQ, 4, -1), 0xbc04ffff);
    EXPECT_EQ(insn::sfi(insn::NE, 4, 1), 0xbc240001);
    EXPECT_EQ(insn::sfi(insn::GTU, 4, 2), 0xbc440002);
    EXPECT_EQ(insn::sfi(insn::GEU, 4, 3), 0xbc640003);
    EXPECT_EQ(insn::sfi(insn::LTU, 4, 4), 0xbc840004);
    EXPECT_EQ(insn::sfi(insn::LEU, 4, 5), 0xbca40005);
    EXPECT_EQ(insn::sfi(insn::GTS, 4, -6), 0xbd44fffa);
    EXPECT_EQ(insn::sfi(insn::GES, 4, 7), 0xbd640007);
    EXPECT_EQ(insn::sfi(insn::LTS, 4, -8), 0xbd84fff8);
    EXPECT_EQ(insn::sfi(insn::LES, 4, 9), 0xbda40009);
    EXPECT_EQ(insn::mac(4, 5), 0xc4042801);
    EXPECT_EQ(insn::macu(4, 5), 0xc4042803);
    EXPECT_EQ(insn::msb(4, 5), 0xc4042802);
    EXPECT_EQ(insn::msbu(4, 5), 0xc4042804);
    EXPECT_EQ(insn::maci(4, -5), 0x4c04fffb);
    EXPECT_EQ(insn::macrc(3), 0x18610000);
    EXPECT_EQ(insn::sys(0x1), 0x20000001);
    EXPECT_EQ(insn::trap(0x2), 0x21000002);
    EXPECT_EQ(insn::rfe(), 0x24000000);
    EXPECT_EQ(insn::lfs(insn::FADD, 3, 4, 5), 0xc8642800);
    EXPECT_EQ(insn::lfs(insn::FSUB, 3, 4, 5), 0xc8642801);
    EXPECT_EQ(insn::lfs(insn::FMUL, 3, 4, 5), 0xc8642802);
    EXPECT_EQ(insn::lfs(insn::FDIV, 3, 4, 5), 0xc8642803);
    EXPECT_EQ(insn::lfs(insn::FITOF, 3, 4, 0), 0xc8640004);
    EXPECT_EQ(insn::lfs(insn::FFTOI, 3, 4, 0), 0xc8640005);
    EXPECT_EQ(insn::lfs(insn::FREM, 3, 4, 5), 0xc8642806);
    EXPECT_EQ(insn::lfs(insn::FMADD, 3, 4, 5), 0xc8642807);
    EXPECT_EQ(insn::lfs(insn::FSFEQ, 0, 4, 5), 0xc8042808);
    EXPECT_EQ(insn::lfs(insn::FSFNE, 0, 4, 5), 0xc8042809);
    EXPECT_EQ(insn::lfs(insn::FSFGT, 0, 4, 5), 0xc804280a);
    EXPECT_EQ(insn::lfs(insn::FSFGE, 0, 4, 5), 0xc804280b);
    EXPECT_EQ(insn::lfs(insn::FSFLT, 0, 4, 5), 0xc804280c);
    EXPECT_EQ(insn::lfs(insn::FSFLE, 0, 4, 5), 0xc804280d);
    EXPECT_EQ(insn::lfd(insn::FADD, 16, 18, 20, 0), 0xca12a010);
    EXPECT_EQ(insn::lfd(insn::FSUB, 16, 20, 24, 7), 0xca14c711);
    EXPECT_EQ(insn::lfd(insn::FMUL, 16, 18, 20, 0), 0xca12a012);
    EXPECT_EQ(insn::lfd(insn::FDIV, 17, 24, 17, 7), 0xca388f13);
    EXPECT_EQ(insn::lfd(insn::FITOF, 24, 17, 0, 6), 0xcb110614);
    EXPECT_EQ(insn::lfd(insn::FFTOI, 17, 17, 0, 6), 0xca310615);
    EXPECT_EQ(insn::lfd(insn::FSFEQ, 0, 16, 18, 0), 0xc8109018);
    EXPECT_EQ(insn::lfd(insn::FSFNE, 0, 16, 18, 0), 0xc8109019);
    EXPECT_EQ(insn::lfd(insn::FSFGT, 0, 21, 17, 3), 0xc8158b1a);
    EXPECT_EQ(insn::lfd(insn::FSFGE, 0, 16, 18, 0), 0xc810901b);
    EXPECT_EQ(insn::lfd(insn::FSFLT, 0, 17, 21, 3), 0xc811ab1c);
    EXPECT_EQ(insn::lfd(insn::FSFLE, 0, 16, 18, 0), 0xc810901d);
}
