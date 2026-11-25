cmake_minimum_required(VERSION 3.16)
project(lr6 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(STUDENT_ID "103" CACHE STRING "Student ID")
math(EXPR SEED "1000 + ${STUDENT_ID} * 97")

find_package(Threads REQUIRED)

add_library(lr6_core STATIC
    src/common/logging.c
    src/common/timing.c
)

target_include_directories(lr6_core PUBLIC include)
target_compile_definitions(lr6_core PUBLIC
    STUDENT_ID=${STUDENT_ID}
    SEED=${SEED}
    _POSIX_C_SOURCE=200809L
    _DEFAULT_SOURCE
)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(lr6_core PRIVATE -Wall -Wextra -Wpedantic)
endif()
