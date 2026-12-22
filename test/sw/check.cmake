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


# Runs a program on the simulator and checks that every line from the given
# file shows up in its output, in the same order. Usage:
#   cmake -DSIM=<or1kiss> -DELF=<program> -DEXPECT=<file> -P check.cmake

execute_process(COMMAND ${SIM} -e ${ELF}
                OUTPUT_VARIABLE output
                RESULT_VARIABLE result)

message("${output}")

if(NOT result EQUAL 0)
    message(FATAL_ERROR "simulation exited with ${result}")
endif()

file(STRINGS ${EXPECT} lines)

set(pos 0)
foreach(line IN LISTS lines)
    string(SUBSTRING "${output}" ${pos} -1 remaining)
    string(FIND "${remaining}" "${line}" idx)
    if(idx EQUAL -1)
        message(FATAL_ERROR "missing expected output: '${line}'")
    endif()
    string(LENGTH "${line}" len)
    math(EXPR pos "${pos} + ${idx} + ${len}")
endforeach()
