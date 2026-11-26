cmake_minimum_required(VERSION 3.16)
project(lr6 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(STUDENT_ID "103" CACHE STRING "Student ID")
math(EXPR SEED "1000 + ${STUDENT_ID} * 97")

find_package(X11 REQUIRED)
find_package(Threads REQUIRED)

add_library(lr6_core STATIC
    src/common/logging.c
    src/common/timing.c
    src/common/message.c
    src/common/hook.c
    src/common/stats.c
    src/platform/timer.c
    src/platform/message_queue.c
    src/platform/ui.c
)

target_include_directories(lr6_core PUBLIC include)
target_link_libraries(lr6_core PUBLIC X11::X11 rt)
target_compile_definitions(lr6_core PUBLIC
    STUDENT_ID=${STUDENT_ID}
    SEED=${SEED}
    _POSIX_C_SOURCE=200809L
    _DEFAULT_SOURCE
)

enable_testing()
foreach(test_name hook stats)
    add_executable(test_${test_name} tests/test_${test_name}.c)
    target_link_libraries(test_${test_name} PRIVATE lr6_core)
    add_test(NAME ${test_name} COMMAND test_${test_name})
endforeach()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(lr6_core PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(test_hook PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(test_stats PRIVATE -Wall -Wextra -Wpedantic)
endif()
