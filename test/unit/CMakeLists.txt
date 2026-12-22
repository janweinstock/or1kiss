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


macro(or1kiss_unit_test test)
    add_executable(${test} ${test}.cpp)
    target_link_libraries(${test} or1kiss gtest gmock gtest_main)
    target_include_directories(${test} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_options(${test} PRIVATE ${MWR_COMPILER_WARN_FLAGS})
    set_target_properties(${test} PROPERTIES CXX_CLANG_TIDY "${OR1KISS_LINTER}")
    set_target_properties(${test} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/bin)
    add_test(NAME unit/${test} COMMAND ${test})
    set_tests_properties(unit/${test} PROPERTIES ENVIRONMENT "${OR1KISS_ENVVAR}")
    set_tests_properties(unit/${test} PROPERTIES TIMEOUT 60)
endmacro()

or1kiss_unit_test(version)
or1kiss_unit_test(decode)
or1kiss_unit_test(alu)
or1kiss_unit_test(core)
or1kiss_unit_test(gdb)
or1kiss_unit_test(elf)
or1kiss_unit_test(system)
or1kiss_unit_test(fpu)
