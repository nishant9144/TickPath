cmake_minimum_required(VERSION 3.16)
project(tickpath CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Wpedantic)

if(APPLE AND CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
  set(OpenMP_CXX_FLAGS "-Xclang -fopenmp")
  set(OpenMP_CXX_INCLUDE_DIR "/opt/homebrew/opt/libomp/include")
  set(OpenMP_CXX_LIB_NAMES "omp")
  set(OpenMP_omp_LIBRARY "/opt/homebrew/opt/libomp/lib/libomp.dylib")
endif()

find_package(OpenMP REQUIRED)

add_library(tp_wire src/wire/wire.cpp)
target_include_directories(tp_wire PUBLIC include)

add_library(tp_book src/book/book.cpp)
target_include_directories(tp_book PUBLIC include)
target_link_libraries(tp_book PUBLIC tp_wire)

add_library(tp_engine src/engine/engine.cpp)
target_include_directories(tp_engine PUBLIC include)
target_link_libraries(tp_engine PUBLIC tp_book)

include(FetchContent)
FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()
include(GoogleTest)

add_executable(test_wire tests/test_wire.cpp)
target_link_libraries(test_wire PRIVATE tp_wire GTest::gtest_main)
gtest_discover_tests(test_wire)

add_executable(test_engine tests/test_engine.cpp)
target_link_libraries(test_engine PRIVATE tp_engine GTest::gtest_main)
gtest_discover_tests(test_engine)

add_executable(bench_latency src/bench/bench_latency.cpp)
target_link_libraries(bench_latency PRIVATE tp_engine OpenMP::OpenMP_CXX)
