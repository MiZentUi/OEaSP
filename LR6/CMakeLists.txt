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
    src/common/message.c
    src/common/stats.c
    src/common/timing.c
    src/common/hook.c
    src/platform/timer.c
    src/platform/message_queue.c
    src/platform/ui.c
)

add_library(lr6_app STATIC
    src/app/app.c
    src/app/cli.c
)

target_include_directories(lr6_core PUBLIC include)
target_include_directories(lr6_app PUBLIC include)
target_link_libraries(lr6_core PUBLIC X11::X11 rt)
target_link_libraries(lr6_app PUBLIC lr6_core)

target_compile_definitions(lr6_core PUBLIC
    STUDENT_ID=${STUDENT_ID}
    SEED=${SEED}
    _POSIX_C_SOURCE=200809L
    _DEFAULT_SOURCE
)
target_compile_definitions(lr6_app PUBLIC
    STUDENT_ID=${STUDENT_ID}
    SEED=${SEED}
)

add_executable(lr6 src/app/main.c)
target_link_libraries(lr6 PRIVATE lr6_app)

enable_testing()
foreach(test_name stats hook cli)
    add_executable(test_${test_name} tests/test_${test_name}.c)
    target_link_libraries(test_${test_name} PRIVATE lr6_app)
    add_test(NAME ${test_name} COMMAND test_${test_name})
endforeach()

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(lr6_core PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(lr6_app PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(lr6 PRIVATE -Wall -Wextra -Wpedantic)
    foreach(test_name stats hook cli)
        target_compile_options(test_${test_name} PRIVATE -Wall -Wextra -Wpedantic)
    endforeach()
endif()
