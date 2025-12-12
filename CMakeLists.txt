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

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Test executable
add_executable(test_lockfree
    tests/test_lockfree.cpp
)

# Example executable
add_executable(example_usage
    examples/example_usage.cpp
)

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

