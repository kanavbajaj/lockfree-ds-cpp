# Quick Build Guide

## Windows (PowerShell)

```powershell
# Create build directory
mkdir build
cd build

# Configure with CMake
cmake ..

# Build
cmake --build . --config Release

# Run tests
.\Release\test_lockfree.exe

# Run examples
.\Release\example_usage.exe
```

## Linux/Mac

```bash
# Create build directory
mkdir build
cd build

# Configure and build
cmake ..
make -j4

# Run tests
./test_lockfree

# Run examples
./example_usage
```

## Using with Your Own Project

Simply include the headers:

```cpp
#include "include/lockfree_stack.hpp"
#include "include/lockfree_queue.hpp"
#include "include/lockfree_hash_table.hpp"
```

Make sure to compile with C++17 standard:
- `-std=c++17` (GCC/Clang)
- `/std:c++17` (MSVC)

