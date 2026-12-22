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

// Assembles a small big endian ELF32 file in memory, so that the loader can
// be tested without having a cross compiler around.
class elf_builder
{
private:
    std::vector<u8> m_image;

    void put8(size_t off, u8 val) {
        if (m_image.size() < off + 1)
            m_image.resize(off + 1);
        m_image[off] = val;
    }

    void put16(size_t off, u16 val) {
        put8(off + 0, val >> 8);
        put8(off + 1, val & 0xff);
    }

    void put32(size_t off, u32 val) {
        put16(off + 0, val >> 16);
        put16(off + 2, val & 0xffff);
    }

    void put(size_t off, const std::string& data) {
        for (size_t i = 0; i < data.size(); i++)
            put8(off + i, data[i]);
    }

    void phdr(int idx, u32 off, u32 vaddr, u32 paddr, u32 filesz, u32 memsz,
              u32 flags) {
        size_t base = PHOFF + idx * 32;
        put32(base + 0, PT_LOAD);
        put32(base + 4, off);
        put32(base + 8, vaddr);
        put32(base + 12, paddr);
        put32(base + 16, filesz);
        put32(base + 20, memsz);
        put32(base + 24, flags);
        put32(base + 28, 4);
    }

    void shdr(int idx, u32 name, u32 type, u32 flags, u32 addr, u32 off,
              u32 size, u32 link = 0, u32 info = 0, u32 entsize = 0) {
        size_t base = SHOFF + idx * 40;
        put32(base + 0, name);
        put32(base + 4, type);
        put32(base + 8, flags);
        put32(base + 12, addr);
        put32(base + 16, off);
        put32(base + 20, size);
        put32(base + 24, link);
        put32(base + 28, info);
        put32(base + 32, 4);
        put32(base + 36, entsize);
    }

    void symbol(int idx, u32 name, u32 value, u32 size, u8 type, u16 shndx) {
        size_t base = SYMOFF + idx * 16;
        put32(base + 0, name);
        put32(base + 4, value);
        put32(base + 8, size);
        put8(base + 12, ELF32_ST_INFO(STB_GLOBAL, type));
        put8(base + 13, 0);
        put16(base + 14, shndx);
    }

public:
    enum : u32 {
        PHOFF = 0x34,
        TEXTOFF = 0x100,
        DATAOFF = 0x200,
        SYMOFF = 0x300,
        STROFF = 0x400,
        SHSTROFF = 0x500,
        SHOFF = 0x600,

        TEXT_ADDR = 0x100,
        DATA_VADDR = 0xc0002000,
        DATA_PADDR = 0x2000,
        BSS_SIZE = 16,
    };

    elf_builder(u8 elfclass = ELFCLASS32) {
        // file header
        put(0, std::string(ELFMAG, SELFMAG));
        put8(EI_CLASS, elfclass);
        put8(EI_DATA, ELFDATA2MSB);
        put8(EI_VERSION, EV_CURRENT);
        put16(16, ET_EXEC);
        put16(18, 92); // EM_OPENRISC
        put32(20, EV_CURRENT);
        put32(24, TEXT_ADDR); // entry point
        put32(28, PHOFF);
        put32(32, SHOFF);
        put32(36, 0);  // flags
        put16(40, 52); // header size
        put16(42, 32); // program header size
        put16(44, 2);  // number of program headers
        put16(46, 40); // section header size
        put16(48, 7);  // number of section headers
        put16(50, 6);  // index of section name string table

        // segments
        phdr(0, TEXTOFF, TEXT_ADDR, TEXT_ADDR, 12, 12, PF_R | PF_X);
        phdr(1, DATAOFF, DATA_VADDR, DATA_PADDR, 8, 8 + BSS_SIZE, PF_R | PF_W);

        // .text
        put32(TEXTOFF + 0, insn::addi(3, 0, 1));
        put32(TEXTOFF + 4, insn::nop(NOP_EXIT));
        put32(TEXTOFF + 8, insn::nop());

        // .data
        put32(DATAOFF + 0, 0x11223344);
        put32(DATAOFF + 4, 0x55667788);

        // .strtab and .symtab
        std::string strtab("\0main\0helper\0counter\0other\0", 27);
        put(STROFF, strtab);
        symbol(0, 0, 0, 0, STT_NOTYPE, 0);
        symbol(1, 6, TEXT_ADDR + 8, 4, STT_FUNC, 1);     // helper
        symbol(2, 21, DATA_VADDR, 0, STT_NOTYPE, 2);     // other
        symbol(3, 13, DATA_VADDR + 4, 4, STT_OBJECT, 2); // counter
        symbol(4, 1, TEXT_ADDR, 8, STT_FUNC, 1);         // main

        // .shstrtab
        std::string shstrtab(
            "\0.text\0.data\0.bss\0.symtab\0.strtab\0.shstrtab\0", 45);
        put(SHSTROFF, shstrtab);

        // sections
        shdr(0, 0, SHT_NULL, 0, 0, 0, 0);
        shdr(1, 1, SHT_PROGBITS, SHF_ALLOC | SHF_EXECINSTR, TEXT_ADDR, TEXTOFF,
             12);
        shdr(2, 7, SHT_PROGBITS, SHF_ALLOC | SHF_WRITE, DATA_VADDR, DATAOFF,
             8);
        shdr(3, 13, SHT_NOBITS, SHF_ALLOC | SHF_WRITE, DATA_VADDR + 8,
             DATAOFF + 8, BSS_SIZE);
        shdr(4, 18, SHT_SYMTAB, 0, 0, SYMOFF, 5 * 16, 5, 1, 16);
        shdr(5, 26, SHT_STRTAB, 0, 0, STROFF, strtab.size());
        shdr(6, 34, SHT_STRTAB, 0, 0, SHSTROFF, shstrtab.size());
    }

    static std::string write(const std::string& name,
                             const std::vector<u8>& data) {
        std::string path = TempDir() + "or1kiss_test_" +
                           std::to_string(getpid()) + "_" + name;
        std::ofstream file(path, std::ios::binary);
        file.write((const char*)data.data(), data.size());
        EXPECT_TRUE(file.good()) << "cannot write " << path;
        return path;
    }

    std::string write(const std::string& name) const {
        return write(name, m_image);
    }
};

class elf_test : public Test
{
public:
    std::string path;

    elf_test(): path(elf_builder().write("program.elf")) {}
    virtual ~elf_test() { remove(path.c_str()); }
};

TEST_F(elf_test, header) {
    elf program(path);
    EXPECT_EQ(program.get_filename(), path);
    EXPECT_EQ(program.get_endianess(), ENDIAN_BIG);
    EXPECT_EQ(program.get_entry_point(), elf_builder::TEXT_ADDR);
    EXPECT_EQ(program.get_num_sections(), 6);
    EXPECT_EQ(program.get_num_symbols(), 5);
    EXPECT_EQ(program.get_sections().size(), 6);
    EXPECT_EQ(program.get_symbols().size(), 5);
}

TEST_F(elf_test, sections) {
    elf program(path);

    elf_section* text = program.find_section(".text");
    ASSERT_NE(text, nullptr);
    EXPECT_EQ(text->get_name(), ".text");
    EXPECT_EQ(text->get_size(), 12);
    EXPECT_EQ(text->get_virt_addr(), elf_builder::TEXT_ADDR);
    EXPECT_EQ(text->get_phys_addr(), elf_builder::TEXT_ADDR);
    EXPECT_TRUE(text->needs_alloc());
    EXPECT_TRUE(text->is_executable());
    EXPECT_FALSE(text->is_writeable());
    EXPECT_TRUE(text->contains(elf_builder::TEXT_ADDR + 11));
    EXPECT_FALSE(text->contains(elf_builder::TEXT_ADDR + 12));
    EXPECT_EQ(program.find_section(elf_builder::TEXT_ADDR), text);

    // data is linked to a virtual address, but loaded somewhere else
    elf_section* data = program.find_section(".data");
    ASSERT_NE(data, nullptr);
    EXPECT_EQ(data->get_size(), 8);
    EXPECT_EQ(data->get_virt_addr(), elf_builder::DATA_VADDR);
    EXPECT_EQ(data->get_phys_addr(), elf_builder::DATA_PADDR);
    EXPECT_TRUE(data->needs_alloc());
    EXPECT_TRUE(data->is_writeable());
    EXPECT_FALSE(data->is_executable());
    EXPECT_EQ(data->offset(elf_builder::DATA_VADDR + 4), 4);
    EXPECT_EQ(data->to_phys(elf_builder::DATA_VADDR + 4),
              elf_builder::DATA_PADDR + 4);

    elf_section* bss = program.find_section(".bss");
    ASSERT_NE(bss, nullptr);
    EXPECT_EQ(bss->get_size(), elf_builder::BSS_SIZE);
    EXPECT_EQ(bss->get_virt_addr(), elf_builder::DATA_VADDR + 8);
    EXPECT_EQ(bss->get_phys_addr(), elf_builder::DATA_PADDR + 8);

    elf_section* symtab = program.find_section(".symtab");
    ASSERT_NE(symtab, nullptr);
    EXPECT_FALSE(symtab->needs_alloc());

    EXPECT_EQ(program.find_section(".nothing"), nullptr);
    EXPECT_EQ(program.find_section(0x12345678), nullptr);

    EXPECT_EQ(program.to_phys(elf_builder::DATA_VADDR + 4),
              elf_builder::DATA_PADDR + 4);
    EXPECT_EQ(program.to_phys(0x12345678), 0x12345678);
}

TEST_F(elf_test, symbols) {
    elf program(path);

    elf_symbol* main = program.find_symbol("main");
    ASSERT_NE(main, nullptr);
    EXPECT_EQ(main->get_name(), "main");
    EXPECT_EQ(main->get_virt_addr(), elf_builder::TEXT_ADDR);
    EXPECT_EQ(main->get_phys_addr(), elf_builder::TEXT_ADDR);
    EXPECT_EQ(main->get_type(), ELF_SYM_FUNCTION);
    EXPECT_TRUE(main->is_function());
    EXPECT_FALSE(main->is_object());

    elf_symbol* counter = program.find_symbol("counter");
    ASSERT_NE(counter, nullptr);
    EXPECT_EQ(counter->get_virt_addr(), elf_builder::DATA_VADDR + 4);
    EXPECT_EQ(counter->get_phys_addr(), elf_builder::DATA_PADDR + 4);
    EXPECT_TRUE(counter->is_object());

    elf_symbol* other = program.find_symbol("other");
    ASSERT_NE(other, nullptr);
    EXPECT_EQ(other->get_type(), ELF_SYM_UNKNOWN);

    EXPECT_EQ(program.find_symbol("nothing"), nullptr);
    EXPECT_EQ(program.find_symbol(elf_builder::TEXT_ADDR), main);
    EXPECT_EQ(program.find_symbol(elf_builder::TEXT_ADDR + 4), nullptr);

    elf_symbol* helper = program.find_symbol("helper");
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(program.find_function(elf_builder::TEXT_ADDR), main);
    EXPECT_EQ(program.find_function(elf_builder::TEXT_ADDR + 4), main);
    EXPECT_EQ(program.find_function(elf_builder::TEXT_ADDR + 8), helper);
    EXPECT_EQ(program.find_function(elf_builder::TEXT_ADDR - 4), nullptr);

    EXPECT_THAT(program.get_functions(), ElementsAre(main, helper));
    EXPECT_THAT(program.get_objects(), ElementsAre(counter));
}

TEST_F(elf_test, load) {
    machine m;
    memset(m.env.data(), 0xff, m.env.size());

    elf program(path);
    internal::CaptureStderr();
    program.load(&m.env, true);
    std::string output = internal::GetCapturedStderr();
    EXPECT_THAT(output, HasSubstr("loading section '.text'"));
    EXPECT_THAT(output, HasSubstr("loading section '.data'"));
    EXPECT_THAT(output, Not(HasSubstr("invalid entry point")));
    EXPECT_THAT(output, Not(HasSubstr("warning")));

    EXPECT_EQ(m.env.read32(0x0fc), 0xffffffff);
    EXPECT_EQ(m.env.read32(0x100), insn::addi(3, 0, 1));
    EXPECT_EQ(m.env.read32(0x104), insn::nop(NOP_EXIT));
    EXPECT_EQ(m.env.read32(0x108), insn::nop());
    EXPECT_EQ(m.env.read32(0x10c), 0xffffffff);

    // data ends up at its physical address, bss must be cleared
    EXPECT_EQ(m.env.read32(0x1ffc), 0xffffffff);
    EXPECT_EQ(m.env.read32(0x2000), 0x11223344);
    EXPECT_EQ(m.env.read32(0x2004), 0x55667788);
    for (u32 i = 0; i < elf_builder::BSS_SIZE; i += 4)
        EXPECT_EQ(m.env.read32(0x2008 + i), 0);
    EXPECT_EQ(m.env.read32(0x2008 + elf_builder::BSS_SIZE), 0xffffffff);

    // loaded program needs to be executable
    internal::CaptureStdout();
    EXPECT_EQ(m.cpu.run(), STEP_EXIT);
    EXPECT_EQ(internal::GetCapturedStdout(), "(or1kiss) exit(1)\n");
}

TEST_F(elf_test, load_transactions) {
    machine m(0x10000, false);
    elf program(path);
    program.load(&m.env);
    EXPECT_EQ(m.env.read32(0x100), insn::addi(3, 0, 1));
    EXPECT_EQ(m.env.read32(0x2004), 0x55667788);
    EXPECT_EQ(m.env.num_transactions, 3);
}

TEST_F(elf_test, load_out_of_range) {
    machine m(0x1000); // too small to hold the data section
    elf program(path);
    internal::CaptureStderr();
    program.load(&m.env);
    std::string output = internal::GetCapturedStderr();
    EXPECT_THAT(output, HasSubstr("cannot load section '.data'"));
    EXPECT_EQ(m.env.read32(0x100), insn::addi(3, 0, 1));
}

TEST_F(elf_test, dump) {
    elf program(path);
    internal::CaptureStderr();
    program.dump();
    std::string output = internal::GetCapturedStderr();
    EXPECT_THAT(output, HasSubstr(".text"));
    EXPECT_THAT(output, HasSubstr("main"));
    EXPECT_THAT(output, HasSubstr("big"));
}

TEST(elf_errors, missing_file) {
    EXPECT_THROW(elf("/this/file/does/not/exist.elf"), or1kiss::exception);
}

TEST(elf_errors, not_an_elf_file) {
    std::string text = "this is definitely not an elf file";
    std::string path = elf_builder::write(
        "invalid.elf", std::vector<u8>(text.begin(), text.end()));
    EXPECT_THROW(elf program(path), or1kiss::exception);
    remove(path.c_str());

    path = elf_builder::write("empty.elf", {});
    EXPECT_THROW(elf program(path), or1kiss::exception);
    remove(path.c_str());
}

TEST(elf_errors, wrong_class) {
    std::string path = elf_builder(ELFCLASS64).write("elf64.elf");
    EXPECT_THROW(elf program(path), or1kiss::exception);
    remove(path.c_str());
}
