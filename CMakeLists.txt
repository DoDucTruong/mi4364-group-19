cmake_minimum_required(VERSION 3.20)
project(parallel_sieve LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (MSVC)
    add_compile_options(/utf-8)
endif()

if (NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(OpenMP REQUIRED)

add_library(sieve
    src/sieve_basic.cpp 
    src/sieve_segmented.cpp
    src/sieve_parallel.cpp
)

target_include_directories(sieve PUBLIC include)
target_link_libraries(sieve PUBLIC OpenMP::OpenMP_CXX)

add_library(dot_product src/dot_product.cpp)
target_include_directories(dot_product PUBLIC include)
target_link_libraries(dot_product PUBLIC OpenMP::OpenMP_CXX)

add_library(benchmark_support src/benchmark.cpp)
target_include_directories(benchmark_support PUBLIC include)

add_executable(test_sieve tests/test_sieve.cpp)
target_link_libraries(test_sieve PRIVATE sieve)

add_executable(test_dot_product tests/test_dot_product.cpp)
target_link_libraries(test_dot_product PRIVATE dot_product)

add_executable(test_benchmark tests/test_benchmark.cpp)
target_link_libraries(test_benchmark PRIVATE benchmark_support)

add_executable(bench_dot_product bench/dot_product_benchmark.cpp)
target_link_libraries(bench_dot_product PRIVATE dot_product benchmark_support)

add_executable(bench_sieve bench/sieve_benchmark.cpp)
target_link_libraries(bench_sieve PRIVATE sieve benchmark_support)

enable_testing() 
add_test(NAME sieve_basic COMMAND test_sieve basic)
add_test(NAME sieve_segmented COMMAND test_sieve segmented)
add_test(NAME sieve_parallel COMMAND test_sieve parallel)
add_test(NAME dot_product COMMAND test_dot_product)
add_test(NAME benchmark_support COMMAND test_benchmark)