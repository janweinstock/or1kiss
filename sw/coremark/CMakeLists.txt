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

# coremark needs to run for at least ten seconds to produce a valid result,
# the regular variant is kept short and is only used for testing
function(add_coremark name iterations)
    add_executable(${name} core_list_join.c core_main.c core_matrix.c
                           core_portme.c core_state.c core_util.c clock.c)
    target_compile_definitions(${name} PRIVATE -DSEED_METHOD=SEED_VOLATILE)
    target_compile_definitions(${name} PRIVATE -DPERFORMANCE_RUN=1)
    target_compile_definitions(${name} PRIVATE -DITERATIONS=${iterations})
    target_compile_definitions(${name} PRIVATE -DFLAGS_STR=\"${CMAKE_C_FLAGS}\")
    target_compile_options(${name} PRIVATE -Wno-implicit-function-declaration)
    install(TARGETS ${name} DESTINATION sw)
endfunction()

add_coremark(coremark 100)
add_coremark(coremark-long 4000)
