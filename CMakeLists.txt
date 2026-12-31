cmake_minimum_required(VERSION 3.20)
project(limit_order_book LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra)

add_library(order_book src/order_book.cpp)
target_include_directories(order_book PUBLIC src)

add_executable(lob src/main.cpp)
target_link_libraries(lob PRIVATE order_book)

add_executable(tests tests/test_order_book.cpp)
target_link_libraries(tests PRIVATE order_book)


add_executable(bench bench/benchmark.cpp)
target_link_libraries(bench PRIVATE order_book)
