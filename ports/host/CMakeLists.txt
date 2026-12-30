# SPDX-License-Identifier: BSD-2-Clause-Patent
cmake_minimum_required(VERSION 3.16)
project(SmartPalmHostReplay LANGUAGES C CXX)
enable_testing()
add_subdirectory(../.. smartpalm)

set(OPD_ROOT "" CACHE PATH "OPD2515 source checkout")
set(NVT_ROOT "" CACHE PATH "ShengNovatekTouch source checkout")
if(NOT EXISTS "${OPD_ROOT}/tests/touch_eval_bench.cpp" OR
   NOT EXISTS "${NVT_ROOT}/NvtTouchCore.c")
    message(FATAL_ERROR "Set OPD_ROOT and NVT_ROOT to the source trees in README.md")
endif()

add_executable(opd_replay opd.cpp)
target_include_directories(opd_replay PRIVATE
    "${OPD_ROOT}/tests" "${OPD_ROOT}/board/opd2515/package")
add_executable(nvt_replay nvt.cpp "${NVT_ROOT}/NvtTouchCore.c")
target_compile_features(nvt_replay PRIVATE c_std_11)
target_include_directories(nvt_replay PRIVATE "${NVT_ROOT}")
foreach(port opd nvt)
    target_link_libraries(${port}_replay PRIVATE SmartPalm::smartpalm)
    add_test(NAME ${port} COMMAND ${port}_replay)
endforeach()
