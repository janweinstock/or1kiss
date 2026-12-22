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

# time is measured in seconds, so whetstone needs to run for a while to
# produce an accurate result; the regular variant is only used for testing
function(add_whetstone name loops)
    add_executable(${name} whetstone.c gettimeofday.c)
    target_compile_definitions(${name} PRIVATE -DPRINTOUT)
    target_compile_definitions(${name} PRIVATE -DNUMBER_OF_LOOPS=${loops})
    target_link_libraries(${name} m)
    install(TARGETS ${name} DESTINATION sw)
endfunction()

add_whetstone(whetstone 100)
add_whetstone(whetstone-long 1000)
