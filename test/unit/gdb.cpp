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

#include <thread>
#include <arpa/inet.h>

using namespace testing;
using namespace or1kiss;

// Finds a tcp port that is currently not in use
static u16 find_free_port() {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    EXPECT_GE(fd, 0);

    struct sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    EXPECT_EQ(bind(fd, (struct sockaddr*)&addr, sizeof(addr)), 0);

    socklen_t len = sizeof(addr);
    EXPECT_EQ(getsockname(fd, (struct sockaddr*)&addr, &len), 0);
    close(fd);
    return ntohs(addr.sin_port);
}

// Minimal client for the gdb remote serial protocol
class gdb_client
{
private:
    int m_fd;

    char recv_char() {
        char c = 0;
        if (::recv(m_fd, &c, 1, 0) != 1)
            return 0;
        return c;
    }

    void send_raw(const std::string& data) {
        EXPECT_EQ(::send(m_fd, data.data(), data.size(), MSG_NOSIGNAL),
                  (ssize_t)data.size());
    }

public:
    gdb_client(u16 port): m_fd(-1) {
        struct sockaddr_in addr = {};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = htons(port);

        // server might not be listening yet, so retry for a while
        for (int i = 0; i < 5000 && m_fd < 0; i++) {
            int fd = socket(AF_INET, SOCK_STREAM, 0);
            if (fd < 0)
                break;

            if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) == 0) {
                m_fd = fd;
            } else {
                ::close(fd);
                usleep(1000);
            }
        }

        EXPECT_GE(m_fd, 0) << "failed to connect to port " << port;

        // never wait forever for a response
        struct timeval timeout = { 10, 0 };
        setsockopt(m_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    }

    ~gdb_client() { disconnect(); }

    void disconnect() {
        if (m_fd >= 0)
            ::close(m_fd);
        m_fd = -1;
    }

    void send_break() { send_raw(std::string(1, 0x03)); }

    void send(const std::string& data) {
        u8 sum = 0;
        for (char c : data)
            sum += (u8)c;

        char checksum[4];
        snprintf(checksum, sizeof(checksum), "#%02x", sum);
        send_raw("$" + data + checksum);
        EXPECT_EQ(recv_char(), '+') << "packet " << data << " not accepted";
    }

    std::string recv() {
        char c;
        do {
            c = recv_char();
        } while (c != '$' && c != 0);

        if (c == 0)
            return "<timeout>";

        std::string data;
        u8 sum = 0;
        while ((c = recv_char()) != '#' && c != 0) {
            data += c;
            sum += (u8)c;
        }

        char checksum[3] = { recv_char(), recv_char(), 0 };
        EXPECT_EQ(strtoul(checksum, NULL, 16), sum) << "packet " << data;
        send_raw("+");
        return data;
    }

    std::string command(const std::string& data) {
        send(data);
        return recv();
    }

    static std::string hexstr(const std::string& text) {
        std::string result;
        char buf[3];
        for (char c : text) {
            snprintf(buf, sizeof(buf), "%02x", (u8)c);
            result += buf;
        }

        return result;
    }
};

class gdb_test : public Test
{
public:
    machine m;
    u16 port;

    gdb_test(): m(), port(find_free_port()) {
        m.load({
            insn::addi(3, 3, 1),     // 0x100
            insn::addi(3, 3, 1),     // 0x104
            insn::ori(4, 0, 0x2000), // 0x108
            insn::sw(4, 3, 0),       // 0x10c
            insn::lwz(5, 4, 4),      // 0x110
            insn::addi(3, 3, 1),     // 0x114
            insn::nop(NOP_EXIT),     // 0x118
        });
    }

    // runs the simulation with the given debug session attached to it
    template <typename SESSION>
    step_result debug(SESSION session) {
        std::thread client([&]() {
            gdb_client client(port);
            session(client);
        });

        internal::CaptureStdout();
        step_result result = STEP_OK;

        {
            gdb debugger(m.cpu, port);
            EXPECT_TRUE(debugger.is_connected());
            EXPECT_EQ(debugger.get_elf(), nullptr);
            result = debugger.run();
            client.join();
        }

        // test failures are reported via stdout as well
        std::string output = internal::GetCapturedStdout();
        if (HasFailure())
            std::cout << output;

        return result;
    }
};

TEST_F(gdb_test, queries) {
    step_result result = debug([&](gdb_client& gdb) {
        EXPECT_EQ(gdb.command("?"), "S05");
        EXPECT_EQ(gdb.command("qSupported:swbreak+"), "PacketSize=4000");
        EXPECT_EQ(gdb.command("qAttached"), "1");
        EXPECT_EQ(gdb.command("qOffsets"), "Text=0;Data=0;Bss=0");
        EXPECT_EQ(gdb.command("Hg0"), "OK");

        // unsupported commands are answered with an empty packet
        EXPECT_EQ(gdb.command("vCont?"), "");
        EXPECT_EQ(gdb.command("qTStatus"), "");
        EXPECT_EQ(gdb.command("y"), "");

        EXPECT_EQ(gdb.command("D"), "OK");
    });

    EXPECT_EQ(result, STEP_EXIT);
    EXPECT_EQ(m.gpr(3), 3);
}

TEST_F(gdb_test, registers) {
    step_result result = debug([&](gdb_client& gdb) {
        EXPECT_EQ(gdb.command("p20"), "00000100"); // ppc
        EXPECT_EQ(gdb.command("p21"), "00000100"); // npc
        EXPECT_EQ(gdb.command("p22"), "00008001"); // sr
        EXPECT_EQ(gdb.command("p3"), "00000000");

        EXPECT_EQ(gdb.command("P6=12345678"), "OK");
        EXPECT_EQ(gdb.command("p6"), "12345678");
        EXPECT_EQ(m.gpr(6), 0x12345678);

        std::string regs = gdb.command("g");
        ASSERT_EQ(regs.size(), 35 * 8);
        EXPECT_EQ(regs.substr(6 * 8, 8), "12345678");
        EXPECT_EQ(regs.substr(33 * 8, 8), "00000100");
        EXPECT_EQ(regs.substr(34 * 8, 8), "00008001");

        regs.replace(7 * 8, 8, "cafebabe");
        regs.replace(33 * 8, 8, "00000104");
        EXPECT_EQ(gdb.command("G" + regs), "OK");
        EXPECT_EQ(gdb.command("p7"), "cafebabe");
        EXPECT_EQ(gdb.command("p6"), "12345678");
        EXPECT_EQ(gdb.command("p21"), "00000104");
        EXPECT_EQ(m.gpr(7), 0xcafebabe);

        EXPECT_EQ(gdb.command("P21=100"), "OK");
        EXPECT_EQ(gdb.command("P22=8201"), "OK");
        EXPECT_EQ(m.sr(), 0x8201);

        // malformed or out of range requests
        EXPECT_EQ(gdb.command("p99"), "E03");
        EXPECT_EQ(gdb.command("P99=1"), "E03");
        EXPECT_EQ(gdb.command("P1"), "E03");
        EXPECT_EQ(gdb.command("G1234"), "E03");

        EXPECT_EQ(gdb.command("D"), "OK");
    });

    EXPECT_EQ(result, STEP_EXIT);
}

TEST_F(gdb_test, memory) {
    step_result result = debug([&](gdb_client& gdb) {
        EXPECT_EQ(gdb.command("m100,8"), "9c6300019c630001");
        EXPECT_EQ(gdb.command("m102,2"), "0001");

        EXPECT_EQ(gdb.command("M2000,4:deadbeef"), "OK");
        EXPECT_EQ(m.env.read32(0x2000), 0xdeadbeef);
        EXPECT_EQ(gdb.command("m2000,4"), "deadbeef");

        // binary data needs to escape the characters #, $ and }
        std::string binary = { 0x01, 0x7d, 0x5d, 0x7d, 0x03, 0x7d, 0x04 };
        EXPECT_EQ(gdb.command("X2004,4:" + binary), "OK");
        EXPECT_EQ(m.env.read32(0x2004), 0x017d2324);
        EXPECT_EQ(gdb.command("m2004,4"), "017d2324");
        EXPECT_EQ(gdb.command("X2004,0:"), "OK");

        // reading across page boundaries
        m.env.write32(0x1ffc, 0x11223344);
        EXPECT_EQ(gdb.command("m1ffc,8"), "11223344deadbeef");

        // malformed or out of range requests
        EXPECT_EQ(gdb.command("m2000"), "E03");
        EXPECT_EQ(gdb.command("M2000,4"), "E03");
        EXPECT_EQ(gdb.command("M2000,4:dead"), "E03");
        EXPECT_EQ(gdb.command("mffff0000,4"), "E03");
        EXPECT_EQ(gdb.command("Mffff0000,4:00000000"), "E03");

        EXPECT_EQ(gdb.command("D"), "OK");
    });

    EXPECT_EQ(result, STEP_EXIT);
    EXPECT_EQ(m.gpr(5), 0x017d2324);
}

TEST_F(gdb_test, stepping) {
    step_result result = debug([&](gdb_client& gdb) {
        EXPECT_EQ(gdb.command("s"), "S05");
        EXPECT_EQ(gdb.command("p21"), "00000104");
        EXPECT_EQ(gdb.command("p3"), "00000001");
        EXPECT_EQ(gdb.command("s"), "S05");
        EXPECT_EQ(gdb.command("p21"), "00000108");
        EXPECT_EQ(gdb.command("p3"), "00000002");
        EXPECT_EQ(gdb.command("D"), "OK");
    });

    EXPECT_EQ(result, STEP_EXIT);
    EXPECT_EQ(m.gpr(3), 3);
}

TEST_F(gdb_test, breakpoints) {
    step_result result = debug([&](gdb_client& gdb) {
        EXPECT_EQ(gdb.command("Z0,108,4"), "OK");
        EXPECT_EQ(gdb.command("Z1,114,4"), "OK");
        EXPECT_EQ(gdb.command("c"), "S05");
        EXPECT_EQ(gdb.command("p21"), "00000108");
        EXPECT_EQ(gdb.command("p3"), "00000002");

        // debuggers remove breakpoints before moving past them
        EXPECT_EQ(gdb.command("z0,108,4"), "OK");
        EXPECT_EQ(gdb.command("c"), "S05");
        EXPECT_EQ(gdb.command("p21"), "00000114");

        EXPECT_EQ(gdb.command("z1,114,4"), "OK");
        EXPECT_TRUE(m.cpu.get_breakpoints().empty());

        EXPECT_EQ(gdb.command("Z9,100,4"), "E03");
        EXPECT_EQ(gdb.command("z9,100,4"), "E03");
        EXPECT_EQ(gdb.command("Z0"), "E03");

        // program runs to completion and reports its exit code
        EXPECT_EQ(gdb.command("c"), "W03");
    });

    EXPECT_EQ(result, STEP_EXIT);
}

TEST_F(gdb_test, watchpoints) {
    step_result result = debug([&](gdb_client& gdb) {
        EXPECT_EQ(gdb.command("Z2,2000,4"), "OK");
        EXPECT_EQ(gdb.command("Z3,2004,4"), "OK");
        EXPECT_EQ(gdb.command("c"), "T05watch:2000;");
        EXPECT_EQ(gdb.command("p21"), "00000110");
        EXPECT_EQ(gdb.command("c"), "T05rwatch:2004;");
        EXPECT_EQ(gdb.command("p21"), "00000114");
        EXPECT_EQ(gdb.command("z2,2000,4"), "OK");
        EXPECT_EQ(gdb.command("z3,2004,4"), "OK");

        EXPECT_EQ(gdb.command("Z4,3000,4"), "OK");
        EXPECT_EQ(m.cpu.get_watchpoints_r().size(), 1);
        EXPECT_EQ(m.cpu.get_watchpoints_w().size(), 1);
        EXPECT_EQ(gdb.command("z4,3000,4"), "OK");
        EXPECT_TRUE(m.cpu.get_watchpoints_r().empty());
        EXPECT_TRUE(m.cpu.get_watchpoints_w().empty());

        EXPECT_EQ(gdb.command("D"), "OK");
    });

    EXPECT_EQ(result, STEP_EXIT);
}

TEST_F(gdb_test, monitor_commands) {
    step_result result = debug([&](gdb_client& gdb) {
        // monitor commands and their text output are hex encoded
        std::string cmd = gdb_client::hexstr("readspr 11"); // SR
        EXPECT_EQ(gdb.command("qRcmd," + cmd), gdb_client::hexstr("    8001"));

        cmd = gdb_client::hexstr("writespr 14 1234"); // FPCSR
        EXPECT_EQ(gdb.command("qRcmd," + cmd), "OK");
        EXPECT_EQ(m.spr(SPR_FPCSR), 0x1234);

        cmd = gdb_client::hexstr("unknown");
        EXPECT_EQ(gdb.command("qRcmd," + cmd), "E03");
        EXPECT_EQ(gdb.command("qRcmd,123"), "E03");

        EXPECT_EQ(gdb.command("D"), "OK");
    });

    EXPECT_EQ(result, STEP_EXIT);
}

TEST_F(gdb_test, interrupt) {
    // replace the program with an endless loop
    m.load({
        insn::j(0),          // 0x100
        insn::nop(),         // 0x104
        insn::nop(NOP_EXIT), // 0x108
    });

    step_result result = debug([&](gdb_client& gdb) {
        gdb.send("c");
        usleep(10000);
        gdb.send_break();
        EXPECT_EQ(gdb.recv(), "S02");

        // leave the loop and let the program finish
        EXPECT_EQ(gdb.command("P21=108"), "OK");
        EXPECT_EQ(gdb.command("D"), "OK");
    });

    EXPECT_EQ(result, STEP_EXIT);
}

TEST_F(gdb_test, kill) {
    step_result result = debug([&](gdb_client& gdb) {
        EXPECT_EQ(gdb.command("s"), "S05");
        gdb.send("k");
    });

    EXPECT_EQ(result, STEP_EXIT);
    EXPECT_EQ(m.gpr(3), 3);
}

TEST_F(gdb_test, connection_lost) {
    step_result result = debug([&](gdb_client& gdb) {
        EXPECT_EQ(gdb.command("s"), "S05");
        EXPECT_EQ(gdb.command("Z0,114,4"), "OK");
        EXPECT_EQ(gdb.command("Z2,2000,4"), "OK");
        gdb.disconnect();
    });

    // simulation must carry on without debugger
    EXPECT_EQ(result, STEP_EXIT);
    EXPECT_EQ(m.gpr(3), 3);
    EXPECT_TRUE(m.cpu.get_breakpoints().empty());
    EXPECT_TRUE(m.cpu.get_watchpoints_w().empty());
}

TEST(rsp, helpers) {
    EXPECT_EQ(checksum("OK"), 0x9a);
    EXPECT_EQ(checksum(""), 0);
    EXPECT_EQ(checksum(NULL), 0);

    EXPECT_EQ(char2int('0'), 0);
    EXPECT_EQ(char2int('9'), 9);
    EXPECT_EQ(char2int('a'), 10);
    EXPECT_EQ(char2int('F'), 15);
    EXPECT_EQ(char2int('x'), 0);

    EXPECT_EQ(int2char(0), '0');
    EXPECT_EQ(int2char(9), '9');
    EXPECT_EQ(int2char(10), 'A');
    EXPECT_EQ(int2char(0x1f), 'F');

    EXPECT_EQ(str2int("12345678", 8), 0x12345678);
    EXPECT_EQ(str2int("deadBEEF", 8), 0xdeadbeef);
    EXPECT_EQ(str2int("abcd", 2), 0xab);

    const char* plain = "ab";
    EXPECT_EQ(char_unescape(plain), 'a');
    EXPECT_EQ(char_unescape(plain), 'b');

    const char* escaped = "}\x03}]";
    EXPECT_EQ(char_unescape(escaped), '#');
    EXPECT_EQ(char_unescape(escaped), '}');
}
