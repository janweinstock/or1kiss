 ##############################################################################
 #                                                                            #
 # Copyright 2026 Jan Henrik Weinstock                                        #
 #                                                                            #
 # Licensed under the Apache License, Version 2.0 (the "License");            #
 # you may not use this file except in compliance with the License.           #
 # You may obtain a copy of the License at                                    #
 #                                                                            #
 #     http://www.apache.org/licenses/LICENSE-2.0                             #
 #                                                                            #
 # Unless required by applicable law or agreed to in writing, software        #
 # distributed under the License is distributed on an "AS IS" BASIS,          #
 # WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.   #
 # See the License for the specific language governing permissions and        #
 # limitations under the License.                                             #
 #                                                                            #
 ##############################################################################


# The sample programs in sw/ need the or1k-elf-gcc cross compiler. They are
# built as an external project, so that the host build is left untouched.
find_program(OR1K_ELF_GCC or1k-elf-gcc)

if(NOT OR1K_ELF_GCC)
    message(STATUS "Could not find or1k-elf-gcc, skipping software tests")
    return()
endif()

message(STATUS "Found or1k-elf-gcc: ${OR1K_ELF_GCC}")
get_filename_component(or1k_elf_bin ${OR1K_ELF_GCC} DIRECTORY)

set(sw_src ${PROJECT_SOURCE_DIR}/sw)
set(sw_bin ${CMAKE_CURRENT_BINARY_DIR}/build)
set(sw_programs coremark dhrystone whetstone)

foreach(prog ${sw_programs})
    list(APPEND sw_elfs ${sw_bin}/${prog}/${prog}.elf)
    list(APPEND sw_elfs ${sw_bin}/${prog}/${prog}-long.elf)
endforeach()

include(ExternalProject)
ExternalProject_Add(or1kiss-sw
    SOURCE_DIR ${sw_src}
    BINARY_DIR ${sw_bin}
    CMAKE_ARGS -DCMAKE_TOOLCHAIN_FILE=${sw_src}/or1k-elf.cmake
               -DCMAKE_PROGRAM_PATH=${or1k_elf_bin}
               -DCMAKE_BUILD_TYPE=Release
    BUILD_ALWAYS ON
    BUILD_BYPRODUCTS ${sw_elfs}
    INSTALL_COMMAND "")

install(PROGRAMS ${sw_elfs} DESTINATION sw)

foreach(prog ${sw_programs})
    add_test(NAME sw/${prog}
             COMMAND ${CMAKE_COMMAND} -DSIM=$<TARGET_FILE:or1kiss-sim>
                     -DELF=${sw_bin}/${prog}/${prog}.elf
                     -DEXPECT=${CMAKE_CURRENT_SOURCE_DIR}/${prog}.expect
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/check.cmake)
    set_tests_properties(sw/${prog} PROPERTIES ENVIRONMENT "${OR1KISS_ENVVAR}")
    set_tests_properties(sw/${prog} PROPERTIES TIMEOUT 300)
endforeach()

# The long running variants produce valid benchmark results, but take too
# much time to be run as tests: use "cmake --build <dir> --target benchmark"
foreach(prog ${sw_programs})
    list(APPEND sw_benchmarks COMMAND $<TARGET_FILE:or1kiss-sim>
                              -e ${sw_bin}/${prog}/${prog}-long.elf)
endforeach()

add_custom_target(benchmark ${sw_benchmarks}
                  DEPENDS or1kiss-sim or1kiss-sw
                  USES_TERMINAL VERBATIM)
