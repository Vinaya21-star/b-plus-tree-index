cmake_minimum_required(VERSION 3.20)
project(b_plus_tree_index CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Wpedantic)

option(ASAN "Address and undefined behaviour checks" OFF)
if(ASAN)
  # -O1 because the tests check whole trees thousands of times, which takes
  # minutes in an unoptimised build with sanitizers.
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=undefined -g -O1)
  add_link_options(-fsanitize=address,undefined)
endif()

include(FetchContent)
FetchContent_Declare(googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.14.0)
FetchContent_MakeAvailable(googletest)

# The tree is a template, so the library is only a header.
add_library(bplus_tree INTERFACE)
target_include_directories(bplus_tree INTERFACE include)

enable_testing()
add_executable(tests
  tests/check_test.cpp
  tests/insert_find_test.cpp
  tests/insert_order_test.cpp
  tests/random_test.cpp
  tests/range_test.cpp
  tests/split_test.cpp)
target_link_libraries(tests PRIVATE bplus_tree GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(tests)

add_executable(benchmark bench/benchmark.cpp)
target_link_libraries(benchmark PRIVATE bplus_tree)
