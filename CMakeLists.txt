cmake_minimum_required(VERSION 3.28)
project(lab6_fm C)

set(CMAKE_C_STANDARD 11)

set(LLVM_ROOT "C:/Program Files/LLVM")

add_executable(lab6_fm main.c)

#clang-c/Index.h
target_include_directories(lab6_fm PRIVATE
        "${LLVM_ROOT}/include"
)

#libclang.lib
target_link_libraries(lab6_fm PRIVATE
        "${LLVM_ROOT}/lib/libclang.lib"
)
