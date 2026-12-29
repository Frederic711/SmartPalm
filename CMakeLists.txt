# SPDX-License-Identifier: BSD-2-Clause-Patent
cmake_minimum_required(VERSION 3.16)
project(SmartPalm VERSION 0.1.0 LANGUAGES CXX)

add_library(smartpalm INTERFACE)
add_library(SmartPalm::smartpalm ALIAS smartpalm)
target_compile_features(smartpalm INTERFACE cxx_std_17)
target_include_directories(smartpalm INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    add_executable(smartpalm_demo examples/compare.cpp)
    target_link_libraries(smartpalm_demo PRIVATE SmartPalm::smartpalm)
    include(CTest)
    if(BUILD_TESTING)
        add_executable(smartpalm_tests tests/candidate.cpp)
        target_link_libraries(smartpalm_tests PRIVATE SmartPalm::smartpalm)
        add_test(NAME candidate COMMAND smartpalm_tests)
        add_test(NAME compare COMMAND smartpalm_demo)
        set_tests_properties(compare PROPERTIES PASS_REGULAR_EXPRESSION "START MOTION +HOLD")
    endif()
endif()
