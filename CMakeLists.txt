cmake_minimum_required(VERSION 3.10)
project(LockFreeDataStructures VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler options
if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -pedantic)
endif()

# Optional sanitizer build, e.g. -DLOCKFREE_SANITIZER=address or =thread
set(LOCKFREE_SANITIZER "" CACHE STRING "Build with a sanitizer: address or thread")
if(LOCKFREE_SANITIZER AND NOT MSVC)
    set(SANITIZER_FLAGS "-fsanitize=${LOCKFREE_SANITIZER} -fno-omit-frame-pointer -g")
    if(LOCKFREE_SANITIZER STREQUAL "thread" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        # GCC warns that TSan does not model atomic_thread_fence
        set(SANITIZER_FLAGS "${SANITIZER_FLAGS} -Wno-tsan")
    endif()
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${SANITIZER_FLAGS}")
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=${LOCKFREE_SANITIZER}")
endif()

find_package(Threads REQUIRED)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Test executable
add_executable(test_lockfree
    tests/test_lockfree.cpp
)
target_link_libraries(test_lockfree Threads::Threads)

# Example executable
add_executable(example_usage
    examples/example_usage.cpp
)
target_link_libraries(example_usage Threads::Threads)

# Enable testing
enable_testing()
add_test(NAME LockFreeTests COMMAND test_lockfree)

# Installation (optional)
install(TARGETS test_lockfree example_usage
    RUNTIME DESTINATION bin
)

install(DIRECTORY include/
    DESTINATION include
    FILES_MATCHING PATTERN "*.hpp"
)

