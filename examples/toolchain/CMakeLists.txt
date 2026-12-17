cmake_minimum_required(VERSION 3.20)
project(toolchain_demo LANGUAGES C CXX)

add_executable(hello_cpp hello.cpp)
target_compile_features(hello_cpp PRIVATE cxx_std_17)
target_compile_options(hello_cpp PRIVATE -Wall -Wextra)
