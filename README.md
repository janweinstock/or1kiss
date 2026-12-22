# OpenRISC 1000 Instruction Set Simulator (or1kiss)

This repository contains the source code of `or1kiss`. It is an instruction
set simulator (ISS) for the OpenRISC 1000 architecture that supports the
`ORBIS32`, `ORFPX32` and `ORFPX64` instruction sets. The ISS employs a
decode cache to accelerate its regular interpretative execution and usually
achieves around 10-50 MIPS. While the repository also provides a standalone
simulator, `or1kiss` has been primarily designed to be embedded into system
level simulators, e.g. SystemC and TLM based virtual platforms.

[![Build Status](https://github.com/janweinstock/or1kiss/actions/workflows/cmake.yml/badge.svg)](https://github.com/janweinstock/or1kiss/actions/workflows/cmake.yml)
[![Sanitizer Status](https://github.com/janweinstock/or1kiss/actions/workflows/asan.yml/badge.svg)](https://github.com/janweinstock/or1kiss/actions/workflows/asan.yml)
[![Lint Status](https://github.com/janweinstock/or1kiss/actions/workflows/lint.yml/badge.svg)](https://github.com/janweinstock/or1kiss/actions/workflows/lint.yml)
[![Style Check](https://github.com/janweinstock/or1kiss/actions/workflows/style.yml/badge.svg)](https://github.com/janweinstock/or1kiss/actions/workflows/style.yml)
[![Coverage Status](https://github.com/janweinstock/or1kiss/actions/workflows/coverage.yml/badge.svg)](https://github.com/janweinstock/or1kiss/actions/workflows/coverage.yml)

----
## Build & Installation
Currently, only Linux builds are supported. OSX builds may be possible, but
will require some manual work. Windows is currently not supported.

1. Install prerequisites `cmake`, `ninja` and `libelf`:
    ```
    sudo apt-get install cmake ninja-build libelf-dev  # Ubuntu
    sudo dnf install cmake ninja-build elfutils-libelf-devel  # Fedora, RHEL
    ```

2. Clone the repository including its submodules:
    ```
    git clone --recursive https://github.com/janweinstock/or1kiss.git
    cd or1kiss
    ```

3. Configure, build and test the project using one of the presets:
    ```
    cmake --workflow --preset gcc-release
    ```
   Each preset builds into `BUILD/<preset>/.BUILD` and installs to
   `BUILD/<preset>`. Use `cmake --list-presets` to get a list of all presets:

    | Preset          | Description                                        |
    | --------------- | -------------------------------------------------- |
    | `gcc-release`   | optimized build using gcc                          |
    | `gcc-debug`     | debug build using gcc                              |
    | `gcc-asan`      | gcc build with address sanitizer                   |
    | `gcc-tsan`      | gcc build with thread sanitizer                    |
    | `gcc-ubsan`     | gcc build with undefined behavior sanitizer        |
    | `gcc-coverage`  | gcc debug build that collects code coverage        |
    | `clang-release` | optimized build using clang                        |
    | `clang-debug`   | debug build using clang                            |
    | `clang-tidy`    | clang debug build that runs `clang-tidy`           |

   Debug builds are intended for developers that use `or1kiss` within their
   own simulator and want to track down bugs. They operate around 4x slower
   than optimized release builds and should therefore not be used in
   "productive" environments.

4. Alternatively, configure and build manually. The following options exist:
    * `-DOR1KISS_BUILD_SIM=[ON|OFF]`: build the standalone simulator
      (default: `ON`)
    * `-DOR1KISS_BUILD_TESTS=[ON|OFF]`: build unit tests and sample software
      (default: `OFF`, sample software requires `or1k-elf-gcc`)
    * `-DOR1KISS_COVERAGE=[ON|OFF]`: collect code coverage data
      (default: `OFF`)
    * `-DOR1KISS_LINTER=<linter>`: code linter to run during the build, e.g.
      `clang-tidy` (default: none)

    ```
    cmake -B <build-dir> -DCMAKE_BUILD_TYPE=RELEASE -DCMAKE_INSTALL_PREFIX=<install-dir> .
    cmake --build <build-dir>
    cmake --install <build-dir>
    ```
   Besides the regular build types, `ASAN`, `TSAN` and `UBSAN` are available
   for building with sanitizers.

5. After installation, the following new files should be present:
    ```
    <install-dir>/bin/or1kiss                   # standalone simulator
    <install-dir>/lib/libor1kiss.a              # simulator library
    <install-dir>/lib/cmake/or1kiss-config.cmake  # cmake package
    <install-dir>/include/or1kiss.h             # header files
    <install-dir>/sw                            # sample applications (optional)
    ```

----
## Using or1kiss in Your Project
The installation provides a `cmake` package that exports the `or1kiss` target:
```
find_package(or1kiss REQUIRED)
target_link_libraries(<your-target> or1kiss)
```
Point `cmake` to your installation by passing `-Dor1kiss_DIR=<install-dir>/lib/cmake`
or by adding `<install-dir>` to `CMAKE_PREFIX_PATH`. Alternatively, you can add
the repository to your project using `add_subdirectory` and link against the
same target.

----
## Tests
Tests are built when `OR1KISS_BUILD_TESTS` is enabled, which is the case for
all presets. They can be run using `ctest`:
```
ctest --preset gcc-release           # after building the preset, or
ctest --test-dir <build-dir>         # for manual builds
```
* `unit/*` tests run on the host and cover instruction decoding, disassembly,
  integer and floating point instructions, exceptions, interrupts, tick timer,
  MMU, ELF loader and the gdb stub.
* `sw/*` tests run `coremark`, `dhrystone` and `whetstone` in the standalone
  simulator and check their output. They are cross-compiled during the build,
  which requires `or1k-elf-gcc` to be in your `PATH`; otherwise these tests are
  skipped. Prebuilt toolchains are available from the
  [OpenRISC toolchain releases](https://github.com/stffrdhrn/or1k-toolchain-build/releases).

Source code is formatted using `clang-format`; run `./utils/format.py -i` to
format all sources or `./utils/format.py -n` to check them.

----
## Running the Standalone Simulator
The sample software gets installed alongside the standalone simulator and can
be used to try it out, e.g. using the `gcc-release` preset:
```
cd BUILD/gcc-release
bin/or1kiss -e sw/dhrystone.elf
bin/or1kiss -e sw/whetstone.elf
bin/or1kiss -e sw/coremark.elf
```
The simulator forwards the exit code of the simulated program.

The regular sample programs are kept short, since they are also used as tests
and therefore do not run long enough to report valid benchmark results. Use
their long running variants for benchmarking instead:
```
bin/or1kiss -e sw/dhrystone-long.elf
bin/or1kiss -e sw/whetstone-long.elf
bin/or1kiss -e sw/coremark-long.elf
```
Alternatively, run all three using the `benchmark` target:
```
cmake --build --preset gcc-release --target benchmark
```

For example, the output for `coremark` should look similar to this:
```
2K performance run parameters for coremark.
CoreMark Size    : 666
Total ticks      : 20140
Total time (secs): 20.140000
Iterations/Sec   : 165.491559
Iterations       : 3333
Compiler version : GCC4.9.2
Compiler flags   : -mhard-mul -mhard-div -mhard-float -O3 
Memory location  : RAM
seedcrc          : 0xe9f5
[0]crclist       : 0xe714
[0]crcmatrix     : 0x1fd7
[0]crcstate      : 0x8e3a
[0]crcfinal      : 0x0737
Correct operation validated. See readme.txt for run and reporting rules.
CoreMark 1.0 : 165.491559 / GCC4.9.2 -mhard-mul -mhard-div -mhard-float -O3  / Heap
(or1kiss) silent exit(0)
simulation exit
# cycles       : 2018536256
# instructions : 1454515386
# dcc hit rate : 0.999995
# sim duration : 20.1854 seconds
# sim speed    : 58.1492 MIPS
# time taken   : 25.0135 seconds
```
Everything but the last six lines is output generated by the software running
in the simulator. When the simulation ends (e.g. via `l.nop 0x1` or `l.nop 0xc`
instructions), the simulator prints some statistics before exiting:
* **cycles**: cycles executed before program exit. Currently, each instruction
is assumed to consume one cycle, unless it loads from or stores to memory. In that
case, the memory subsystem adds one extra cycles.
* **instructions**: total number of instructions executed before encountering
the exit operation.
* **dcc hit rate**: the decode cache hit rate states the rate that the ISS was
able to skip instruction fetch and decode stages, because it has already
encountered a given instruction previously (e.g. in a loop).
* **sim duration**: simulated time assuming the processor runs at 100MHz.
* **sim speed**: stated in millions of simulated instructions per wall-clock
second (MIPS).
* **time taken**: wall-clock time in seconds from simulator start to exit.

----
## Debugging Target Software
The standalone simulator offers a simplistic gdb stub that can be used for
debugging target software. To run the simulator as a gdb target, use the
following as an example:

```
bin/or1kiss -e sw/dhrystone.elf -p 44044
```
This opens a local TCP port on `localhost:44044` that GDB can connect to:
```
or1k-elf-gdb sw/dhrystone.elf
(gdb) target remote :44044
(gdb) continue
```

----
## Tracing Target Software
Additionally, debugging can also be done via instruction tracing. In order to
get a transaction trace for the first <N> instructions, invoke `or1kiss` like
this:
```
bin/or1kiss -e sw/dhrystone.elf -t trace.txt -i <N>
```
The generated instruction trace can be compared to `or1ksim` traces and should
look like this:
```
cat trace.txt
...
S 00010ea0: b4600001 l.mfspr r3,r0,0x1       r3         = 00000739  flag: 0
S 00010ea4: a4830004 l.andi  r4,r3,0x4       r4         = 00000000  flag: 0
S 00010ea8: e4040000 l.sfeq  r4,r0                                  flag: 1
S 00010eac: 10000021 l.bf    0x21                                   flag: 1
S 00010eb0: 15000000 l.nop   0                                      flag: 1
...
```

These traces can grow huge quite quickly, so make sure to limit the number of
instructions using the `-i <N>` command line switch. Tracing can also be
toggled on and off by the target software itself. This can be useful if code
needs tracing that executes only after some time. To toggle runtime tracing
from software, you can use the following code:
```
static inline void trace_enable() {
    asm volatile ("l.nop 0x8");
}

static inline void trace_disable() {
    asm volatile ("l.nop 0x9");
}
```

----
## License

This project is licensed under the Apache-2.0 license - see the
[LICENSE](LICENSE) file for details.
