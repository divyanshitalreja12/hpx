# Copyright (c) 2026 Divyanshi Talreja
#
# SPDX-License-Identifier: BSL-1.0
# Distributed under the Boost Software License, Version 1.0. (See accompanying
# file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)

cmake_minimum_required(VERSION 3.24)
project(helix_metadata LANGUAGES C CXX)

find_package(Clang REQUIRED CONFIG)
find_package(HPX REQUIRED CONFIG)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
add_library(helix_metadata MODULE metadata.cpp)
target_compile_features(helix_metadata PRIVATE cxx_std_20)
target_include_directories(helix_metadata SYSTEM PRIVATE ${CLANG_INCLUDE_DIRS})
target_link_libraries(helix_metadata PRIVATE clang-cpp LLVM)

add_library(call_sites OBJECT call_sites.cpp)
target_link_libraries(call_sites PRIVATE HPX::hpx)
enable_testing()
add_test(
  NAME helix_metadata
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_metadata.py
          ${CMAKE_BINARY_DIR} $<TARGET_FILE:helix_metadata>
)

add_executable(chunk_demo chunk_demo.cpp)
target_include_directories(chunk_demo SYSTEM PRIVATE ${CLANG_INCLUDE_DIRS})
target_link_libraries(chunk_demo PRIVATE HPX::hpx LLVM)
add_test(
  NAME helix_chunk_demo
  COMMAND
    ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/check_chunk_demo.py
    ${CMAKE_BINARY_DIR} $<TARGET_FILE:helix_metadata> $<TARGET_FILE:chunk_demo>
)

add_executable(chunk_benchmark chunk_benchmark.cpp)
target_include_directories(chunk_benchmark SYSTEM PRIVATE ${CLANG_INCLUDE_DIRS})
target_link_libraries(chunk_benchmark PRIVATE HPX::hpx LLVM)
add_custom_target(
  helix_benchmark
  COMMAND
    ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/benchmark.py
    ${CMAKE_BINARY_DIR} $<TARGET_FILE:helix_metadata>
    $<TARGET_FILE:chunk_benchmark>
  DEPENDS helix_metadata chunk_benchmark
  USES_TERMINAL
)
