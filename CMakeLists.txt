cmake_minimum_required(VERSION 3.20)
project(parallel_sieve LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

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

add_executable(test_sieve tests/test_sieve.cpp)
target_link_libraries(test_sieve PRIVATE sieve)

enable_testing() 
add_test(NAME sieve_basic COMMAND test_sieve basic)
add_test(NAME sieve_segmented COMMAND test_sieve segmented)
add_test(NAME sieve_parallel COMMAND test_sieve parallel)