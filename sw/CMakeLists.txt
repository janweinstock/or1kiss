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


# Sample software for or1kiss; this is a standalone project that needs to be
# configured using the or1k-elf-gcc cross compiler, for example:
#   cmake -B <build-dir> -DCMAKE_TOOLCHAIN_FILE=or1k-elf.cmake <or1kiss>/sw

cmake_minimum_required(VERSION 3.16)
project(or1kiss-sw LANGUAGES C ASM)

set(CMAKE_EXECUTABLE_SUFFIX ".elf")

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_subdirectory(coremark)
add_subdirectory(dhrystone)
add_subdirectory(whetstone)
