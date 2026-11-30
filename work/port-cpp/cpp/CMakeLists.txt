cmake_minimum_required(VERSION 3.28)

project(vrp LANGUAGES CXX VERSION 0.9.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(VRP_ENABLE_TBB        "Enable the pinned oneTBB backend behind ExecutionPolicy" OFF)
option(VRP_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)
option(VRP_BUILD_TESTS       "Build the Catch2 test suite" ON)
set(VRP_SANITIZE "" CACHE STRING "Sanitizer to enable: address|undefined|none")

# Dependency pins live in cmake/dependencies.cmake (FetchContent, archive + sha256).
include(cmake/dependencies.cmake)

find_program(VRP_CCACHE ccache)
if(VRP_CCACHE)
  set(CMAKE_CXX_COMPILER_LAUNCHER "${VRP_CCACHE}")
endif()

add_library(vrp_warnings INTERFACE)
target_compile_options(vrp_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow)
if(VRP_WARNINGS_AS_ERRORS)
  target_compile_options(vrp_warnings INTERFACE -Werror)
endif()
if(VRP_SANITIZE STREQUAL "address")
  target_compile_options(vrp_warnings INTERFACE -fsanitize=address -fno-omit-frame-pointer -g)
  target_link_options(vrp_warnings INTERFACE -fsanitize=address)
elseif(VRP_SANITIZE STREQUAL "undefined")
  target_compile_options(vrp_warnings INTERFACE -fsanitize=undefined -fno-omit-frame-pointer -g)
  target_link_options(vrp_warnings INTERFACE -fsanitize=undefined)
elseif(NOT VRP_SANITIZE STREQUAL "" AND NOT VRP_SANITIZE STREQUAL "none")
  message(FATAL_ERROR "VRP_SANITIZE must be address, undefined or none (got '${VRP_SANITIZE}')")
endif()

# --- domain libraries (layout per concept §11.1) -------------------------------------------
add_library(vrp_core STATIC src/core/version.cpp src/core/instance.cpp src/core/limits.cpp)
target_include_directories(vrp_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(vrp_core PRIVATE VRP_VERSION="${PROJECT_VERSION}")
target_link_libraries(vrp_core PUBLIC vrp_warnings)

add_library(vrp_graph STATIC src/graph/matrix.cpp src/graph/road_graph.cpp src/graph/tour.cpp
               src/graph/two_opt.cpp)
target_include_directories(vrp_graph PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(vrp_graph PUBLIC vrp_core vrp_warnings)

add_library(vrp_io STATIC src/io/csv.cpp src/io/json.cpp src/io/sha256.cpp src/io/config.cpp
             src/io/results.cpp)
target_include_directories(vrp_io PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(vrp_io PUBLIC vrp_core vrp_graph vrp_warnings)

add_library(vrp_parallel STATIC src/parallel/execution.cpp src/parallel/rng_stream.cpp)
target_include_directories(vrp_parallel PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(vrp_parallel PUBLIC vrp_core vrp_warnings)
if(VRP_ENABLE_TBB)
  target_link_libraries(vrp_parallel PUBLIC vrp_parallel_tbb)
endif()

add_library(vrp_genetic STATIC src/genetic/ga_config.cpp src/genetic/operators.cpp src/genetic/engine.cpp)
target_include_directories(vrp_genetic PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(vrp_genetic PUBLIC vrp_core vrp_parallel vrp_warnings)

# vrp_vrp currently carries the splitting seam only; the DP itself arrives in milestone M4.
add_library(vrp_vrp STATIC src/vrp/split.cpp)
target_include_directories(vrp_vrp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(vrp_vrp PUBLIC vrp_core vrp_graph vrp_warnings)

add_library(vrp_pipeline STATIC src/pipeline/report.cpp src/pipeline/parity.cpp
               src/pipeline/pipeline.cpp src/pipeline/sweep.cpp)
target_include_directories(vrp_pipeline PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(vrp_pipeline PUBLIC vrp_core vrp_graph vrp_io vrp_genetic vrp_vrp vrp_parallel vrp_warnings)

# --- application ------------------------------------------------------------------------------
add_executable(vrp-cli app/main.cpp)
target_link_libraries(vrp-cli PRIVATE vrp_pipeline cxxopts::cxxopts vrp_warnings)
set_target_properties(vrp-cli PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/app)

# --- tests ------------------------------------------------------------------------------------
if(VRP_BUILD_TESTS)
  enable_testing()
  add_executable(vrp_tests
    tests/test_core.cpp
    tests/test_io.cpp
    tests/test_matrix.cpp
    tests/test_parallel.cpp
    tests/test_genetic.cpp
    tests/test_pipeline.cpp
    tests/test_units.cpp
    tests/test_road_graph.cpp
    tests/test_store_matrix.cpp
    tests/test_tour.cpp
    tests/test_io_schema.cpp
    tests/test_split.cpp
    tests/test_split_golden.cpp
    tests/test_rng_stream.cpp
    tests/test_genetic_operators.cpp
    tests/test_genetic_engine.cpp
    tests/test_two_opt.cpp
    tests/test_config.cpp
    tests/test_results.cpp
    tests/test_pipeline_run.cpp
    tests/test_parallel_backend.cpp
    tests/test_sweep.cpp
  )
  target_link_libraries(vrp_tests PRIVATE
    vrp_core vrp_io vrp_graph vrp_parallel vrp_genetic vrp_vrp vrp_pipeline
    Catch2::Catch2WithMain vrp_warnings)
  get_filename_component(VRP_DEFAULT_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../data" ABSOLUTE)
  get_filename_component(VRP_DEFAULT_REFERENCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../reference" ABSOLUTE)
  get_filename_component(VRP_DEFAULT_CONFIG_DIR "${CMAKE_CURRENT_SOURCE_DIR}/config" ABSOLUTE)
  target_compile_definitions(vrp_tests PRIVATE
    VRP_TEST_DATA_DIR="${VRP_DEFAULT_DATA_DIR}"
    VRP_TEST_REFERENCE_DIR="${VRP_DEFAULT_REFERENCE_DIR}"
    VRP_TEST_CONFIG_DIR="${VRP_DEFAULT_CONFIG_DIR}")
  include(CTest)
  include(Catch)
  catch_discover_tests(vrp_tests PROPERTIES ENVIRONMENT "VRP_DATA_DIR=${VRP_DEFAULT_DATA_DIR}")
endif()

message(STATUS "vrp ${PROJECT_VERSION}: TBB=${VRP_ENABLE_TBB} sanitize='${VRP_SANITIZE}' ccache=${VRP_CCACHE}")
