 ##############################################################################
 #                                                                            #
 # Copyright 2018 Jan Henrik Weinstock                                        #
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

# dhrystone needs to run for at least two seconds to produce a valid result,
# the regular variant is kept short and is only used for testing
function(add_dhrystone name runs)
    add_executable(${name} dhry_1.c dhry_2.c gettimeofday.c)
    target_compile_definitions(${name} PRIVATE -DTIME)
    target_compile_definitions(${name} PRIVATE -DNUMBER_OF_RUNS=${runs})
    target_compile_options(${name} PRIVATE -Wno-implicit-function-declaration)
    target_compile_options(${name} PRIVATE -Wno-implicit-int)
    set_target_properties(${name} PROPERTIES C_STANDARD 90 C_EXTENSIONS ON)
    install(TARGETS ${name} DESTINATION sw)
endfunction()

add_dhrystone(dhrystone 100000)
add_dhrystone(dhrystone-long 2000000)
