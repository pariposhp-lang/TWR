cmake_minimum_required(VERSION 3.22)
project(ts_core5_tests LANGUAGES C CXX CUDA)

# repo root: tests -> DATA_RX -> Modules -> RC_Ver2_VS
get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
message(STATUS "PROJECT_ROOT = ${PROJECT_ROOT}")

find_package(CUDAToolkit REQUIRED)
find_package(Threads REQUIRED)

# ---- TS + CORE5 thread (Core-5-lite) ----
add_executable(ts_core5_corelite
  ${PROJECT_ROOT}/Modules/DATA_RX/src/target_synthesizer.cu
  ${PROJECT_ROOT}/Modules/DATA_RX/src/core5_processor.c         
  ${PROJECT_ROOT}/Modules/SP/src/spGlobals.c
  ${PROJECT_ROOT}/Modules/SP/src/DR_API.cu          
  ${PROJECT_ROOT}/Modules/SP/src/spAPI.cu           
  ${PROJECT_ROOT}/Modules/SP/src/spBackProjection.cu
  ${PROJECT_ROOT}/Modules/SP/src/spAlgorithms.cu
  ${PROJECT_ROOT}/Modules/SP/src/spCore.c
  ${CMAKE_CURRENT_LIST_DIR}/stubs_core5.cpp
  ${CMAKE_CURRENT_LIST_DIR}/main_core5lite.cpp
  ${PROJECT_ROOT}/Modules/SP/tests/vs_probe.cpp
  ${CMAKE_CURRENT_LIST_DIR}/log_stubs.c
)

target_include_directories(ts_core5_corelite PRIVATE
  ${PROJECT_ROOT}/Modules/SP/inc
  ${PROJECT_ROOT}/Modules/DATA_RX/inc
  ${PROJECT_ROOT}/Modules/VS/inc
  ${PROJECT_ROOT}/Modules/MAIN/inc
)

#target_compile_definitions(ts_core5_corelite PRIVATE
#  Tgt_synthesis           # makes core5 use the synth path instead of PCIe
#  MAIN_DBG_STATUS_PRINT   # optional: print debug status
#)
target_compile_definitions(ts_core5_corelite PRIVATE)

set_target_properties(ts_core5_corelite PROPERTIES
  CUDA_SEPARABLE_COMPILATION ON
  CUDA_ARCHITECTURES 87    # Jetson Orin
)

target_link_libraries(ts_core5_corelite PRIVATE
  CUDA::cudart
  CUDA::cufft
  Threads::Threads
  rt                        # needed on some distros for sem_t/clock_gettime
)
