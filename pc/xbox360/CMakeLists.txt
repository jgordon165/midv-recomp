# The V-Unit machine (Cruis'n USA, Cruis'n World, Off Road Challenge) for the Xbox 360, and the checks of its shared code
# on both byte orders (README.md). A project of its own: ../CMakeLists.txt is the Windows program and stays upstream's.
cmake_minimum_required(VERSION 3.20)
project(midv_xbox360 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(PC ${CMAKE_CURRENT_SOURCE_DIR}/..)
find_package(Threads REQUIRED)

add_library(midv_core STATIC
  ${PC}/src/cpu/tms320c3x/tms320c3x.cpp ${PC}/src/cpu/tms320c3x/tms320c3x_jit.cpp ${PC}/src/cpu/tms320c3x/tms320c3x_recomp.cpp
  ${PC}/src/cpu/adsp2100/adsp2100.cpp ${PC}/src/cpu/adsp2100/adsp2100_recomp.cpp
  ${PC}/src/compat/cruisn_rc_host.cpp
  ${PC}/src/machine/midvunit.cpp ${PC}/src/machine/cmos.cpp ${PC}/src/machine/nvram_manager.cpp ${PC}/src/machine/rom_patches.cpp
  ${PC}/src/machine/dcs_worker.cpp ${PC}/src/machine/telemetry.cpp ${PC}/src/machine/link_smooth.cpp ${PC}/src/machine/vunit_interp.cpp
  ${PC}/src/video/png_io.cpp ${PC}/src/video/texrepl.cpp ${PC}/src/audio/dcs.cpp
  ${PC}/third_party/miniz/miniz.c
  link_none.cpp)
target_include_directories(midv_core PUBLIC ${PC}/src ${PC}/third_party/miniz compat)
target_compile_options(midv_core PRIVATE -w -fno-strict-aliasing)   # (upstream's code is built by MSVC, which has no such rule)
target_link_libraries(midv_core PUBLIC Threads::Threads)
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "ppc")
  target_link_libraries(midv_core PUBLIC atomic)   # (64-bit counters shared between threads)
endif()

enable_testing()
foreach(t cpu_probe rom_lanes_test)
  add_executable(${t} tests/${t}.cpp)
  target_link_libraries(${t} PRIVATE midv_core)
  add_test(NAME ${t} COMMAND ${t})
endforeach()
# With a ROM set: the whole machine (not a test: it needs your ROMs)
add_executable(game_probe tests/game_probe.cpp)
target_link_libraries(game_probe PRIVATE midv_core)
