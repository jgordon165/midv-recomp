# The V-Unit machine without its Windows parts, for the console and the checks (PC: the folder pc/)
set(MIDV_CORE_SOURCES
  ${PC}/src/cpu/tms320c3x/tms320c3x.cpp ${PC}/src/cpu/tms320c3x/tms320c3x_jit.cpp ${PC}/src/cpu/tms320c3x/tms320c3x_recomp.cpp
  ${PC}/src/cpu/adsp2100/adsp2100.cpp ${PC}/src/cpu/adsp2100/adsp2100_recomp.cpp
  ${PC}/src/compat/cruisn_rc_host.cpp
  ${PC}/src/machine/midvunit.cpp ${PC}/src/machine/cmos.cpp ${PC}/src/machine/nvram_manager.cpp ${PC}/src/machine/rom_patches.cpp
  ${PC}/src/machine/dcs_worker.cpp ${PC}/src/machine/telemetry.cpp ${PC}/src/machine/link_smooth.cpp ${PC}/src/machine/vunit_interp.cpp
  ${PC}/src/video/png_io.cpp ${PC}/src/video/texrepl.cpp ${PC}/src/audio/dcs.cpp
  ${PC}/third_party/miniz/miniz.c
  ${CMAKE_CURRENT_LIST_DIR}/link_none.cpp)
