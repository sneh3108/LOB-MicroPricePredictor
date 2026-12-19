cmake_minimum_required(VERSION 3.20)
project(lob_microprice_predictor VERSION 1.0.0 LANGUAGES CXX)

option(LOB_ENABLE_ONNX "Build ONNX Runtime inference" OFF)
option(LOB_ENABLE_ARROW "Build Apache Arrow IPC export" OFF)
set(ONNXRUNTIME_ROOT "" CACHE PATH "ONNX Runtime installation prefix")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(lob_core
    src/features.cpp
    src/csv.cpp
    src/backtest.cpp
)
target_include_directories(lob_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(lob_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(lob_features apps/features_main.cpp)
target_link_libraries(lob_features PRIVATE lob_core)

add_executable(lob_backtest apps/backtest_main.cpp)
target_link_libraries(lob_backtest PRIVATE lob_core)

add_executable(lob_bench apps/bench_main.cpp)
target_link_libraries(lob_bench PRIVATE lob_core)

if(LOB_ENABLE_ONNX)
  find_path(ONNXRUNTIME_INCLUDE_DIR onnxruntime_cxx_api.h
    HINTS "${ONNXRUNTIME_ROOT}/include" "${ONNXRUNTIME_ROOT}/include/onnxruntime/core/session"
    REQUIRED)
  find_library(ONNXRUNTIME_LIBRARY onnxruntime
    HINTS "${ONNXRUNTIME_ROOT}/lib" "${ONNXRUNTIME_ROOT}/lib64" REQUIRED)
  add_executable(lob_predict apps/predict_main.cpp src/onnx_predictor.cpp)
  target_include_directories(lob_predict PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
  target_link_libraries(lob_predict PRIVATE lob_core ${ONNXRUNTIME_LIBRARY})
  target_compile_definitions(lob_predict PRIVATE LOB_ENABLE_ONNX=1)
else()
  add_executable(lob_predict apps/predict_stub.cpp)
endif()

enable_testing()
add_executable(lob_tests tests/test_main.cpp)
target_link_libraries(lob_tests PRIVATE lob_core)
add_test(NAME lob_tests COMMAND lob_tests)

if(LOB_ENABLE_ARROW)
  find_package(Arrow CONFIG REQUIRED)
  add_executable(lob_arrow_export apps/arrow_export_main.cpp src/arrow_export.cpp)
  target_include_directories(lob_arrow_export PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  if(TARGET Arrow::arrow_shared)
    target_link_libraries(lob_arrow_export PRIVATE lob_core Arrow::arrow_shared)
  elseif(TARGET Arrow::arrow_static)
    target_link_libraries(lob_arrow_export PRIVATE lob_core Arrow::arrow_static)
  else()
    message(FATAL_ERROR "Arrow package found but no Arrow::arrow_shared/static target")
  endif()
endif()
