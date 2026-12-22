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

cmake_minimum_required(VERSION 3.16)
project(or1kiss VERSION 2026.12.22 LANGUAGES C CXX)

option(OR1KISS_BUILD_SIM "Build the standalone simulator" ON)
option(OR1KISS_BUILD_TESTS "Build unit tests" OFF)
option(OR1KISS_COVERAGE "Generate coverage information" OFF)
set(OR1KISS_LINTER "" CACHE STRING "Code linter to use")

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(common)
include(CMakePackageConfigHelpers)

find_package(LibELF REQUIRED)
find_package(Threads REQUIRED)

set(src ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(inc ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(gen ${CMAKE_CURRENT_BINARY_DIR}/gen)

configure_file(${src}/or1kiss/version.h.in
               ${gen}/or1kiss/version.h @ONLY)

add_library(or1kiss STATIC
            ${src}/or1kiss/decode.cpp
            ${src}/or1kiss/disasm.cpp
            ${src}/or1kiss/execute.cpp
            ${src}/or1kiss/insn.cpp
            ${src}/or1kiss/spr.cpp
            ${src}/or1kiss/env.cpp
            ${src}/or1kiss/mmu.cpp
            ${src}/or1kiss/tick.cpp
            ${src}/or1kiss/or1k.cpp
            ${src}/or1kiss/elf.cpp
            ${src}/or1kiss/rsp.cpp
            ${src}/or1kiss/gdb.cpp
            ${src}/or1kiss/exception.cpp
            ${src}/or1kiss/tracing.cpp)

target_compile_options(or1kiss PRIVATE ${MWR_COMPILER_WARN_FLAGS})

# floating point instructions depend on the rounding mode of the host
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set_source_files_properties(${src}/or1kiss/execute.cpp PROPERTIES
                                COMPILE_OPTIONS "-frounding-math")
endif()

target_compile_features(or1kiss PUBLIC cxx_std_17)
target_include_directories(or1kiss PUBLIC ${inc})
target_include_directories(or1kiss PUBLIC ${gen})
target_include_directories(or1kiss PRIVATE ${src})
target_include_directories(or1kiss SYSTEM PUBLIC ${LIBELF_INCLUDE_DIRS})
target_link_libraries(or1kiss PUBLIC ${LIBELF_LIBRARIES})
target_link_libraries(or1kiss PUBLIC Threads::Threads)
target_link_libraries(or1kiss PUBLIC m)

set_target_properties(or1kiss PROPERTIES DEBUG_POSTFIX "d")
set_target_properties(or1kiss PROPERTIES CXX_CLANG_TIDY "${OR1KISS_LINTER}")
set_target_properties(or1kiss PROPERTIES VERSION "${OR1KISS_VERSION}")
set_target_properties(or1kiss PROPERTIES SOVERSION "${OR1KISS_VERSION_MAJOR}")
set_target_properties(or1kiss PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(OR1KISS_COVERAGE)
    target_compile_options(or1kiss PUBLIC --coverage)
    target_link_libraries(or1kiss PUBLIC -lgcov)
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    install(TARGETS or1kiss DESTINATION lib)
    install(DIRECTORY ${inc}/ DESTINATION include)
    install(DIRECTORY ${gen}/ DESTINATION include)

    configure_package_config_file(
        "${src}/or1kiss-config.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/or1kiss-config.cmake"
        INSTALL_DESTINATION lib/cmake)

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/or1kiss-config-version.cmake"
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY ExactVersion)

    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/or1kiss-config.cmake" DESTINATION lib/cmake)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/or1kiss-config-version.cmake" DESTINATION lib/cmake)
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FindLibELF.cmake" DESTINATION lib/cmake)

    if(OR1KISS_BUILD_SIM OR OR1KISS_BUILD_TESTS)
        add_executable(or1kiss-sim ${src}/main.cpp ${src}/memory.cpp)
        target_link_libraries(or1kiss-sim or1kiss)
        target_compile_options(or1kiss-sim PRIVATE ${MWR_COMPILER_WARN_FLAGS})
        set_target_properties(or1kiss-sim PROPERTIES CXX_CLANG_TIDY "${OR1KISS_LINTER}")
        set_target_properties(or1kiss-sim PROPERTIES VERSION "${OR1KISS_VERSION}")
        set_target_properties(or1kiss-sim PROPERTIES SOVERSION "${OR1KISS_VERSION_MAJOR}")
        set_target_properties(or1kiss-sim PROPERTIES OUTPUT_NAME "or1kiss")
        install(TARGETS or1kiss-sim DESTINATION bin)
    endif()

    if(OR1KISS_BUILD_TESTS)
        enable_testing()
        add_subdirectory(test)
    endif()
endif()
