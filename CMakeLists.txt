cmake_minimum_required(VERSION 3.20)
project(tickcore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(tickcore INTERFACE)
target_include_directories(tickcore INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(MSVC)
    target_compile_options(tickcore INTERFACE /W4 /O2)
else()
    target_compile_options(tickcore INTERFACE -O3 -Wall -Wextra -Werror -pthread)
endif()

add_executable(tickcore_bench src/bench_main.cpp)
target_link_libraries(tickcore_bench PRIVATE tickcore)

enable_testing()
add_executable(tickcore_tests tests/test_engine.cpp)
target_link_libraries(tickcore_tests PRIVATE tickcore)
add_test(NAME tickcore_tests COMMAND tickcore_tests)