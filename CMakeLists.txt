cmake_minimum_required(VERSION 3.16)
project(matching_engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(matching_engine src/order_book.cpp)
target_include_directories(matching_engine PUBLIC include)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(matching_engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

find_package(Threads REQUIRED)

add_executable(order_book_tests tests/order_book_tests.cpp)
target_link_libraries(order_book_tests PRIVATE matching_engine Threads::Threads)

add_executable(matching_engine_benchmark benchmarks/benchmark.cpp)
target_link_libraries(matching_engine_benchmark PRIVATE matching_engine)

enable_testing()
add_test(NAME order_book_tests COMMAND order_book_tests)
