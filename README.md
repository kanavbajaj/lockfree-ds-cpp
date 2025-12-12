# Lock-Free Data Structures Library

[![C++17](https://img.shields.io/badge/C++-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)
[![CMake](https://img.shields.io/badge/build-CMake-brightgreen.svg)](https://cmake.org/)

A high-performance implementation of lock-free data structures using atomic operations and modern C++17 features. This project demonstrates advanced concurrency programming techniques suitable for multi-threaded, high-performance applications.

## 🚀 Features

- **Lock-Free Stack**: Treiber's algorithm implementation
- **Lock-Free Queue**: Michael & Scott's algorithm implementation  
- **Lock-Free Hash Table**: Separate chaining with atomic operations
- **Thread-Safe**: All operations are safe for concurrent access
- **Modern C++**: Uses C++17 features (std::atomic, std::optional, smart pointers)
- **Memory Safe**: Proper memory management with RAII principles

## Features

- **Lock-Free Stack**: Treiber's algorithm implementation
- **Lock-Free Queue**: Michael & Scott's algorithm implementation  
- **Lock-Free Hash Table**: Separate chaining with atomic operations
- **Thread-Safe**: All operations are safe for concurrent access
- **Modern C++**: Uses C++17 features (std::atomic, std::optional, smart pointers)
- **Memory Safe**: Proper memory management with RAII principles

## Algorithms Used

### Lock-Free Stack (Treiber's Algorithm)
- Uses Compare-And-Swap (CAS) operations on head pointer
- O(1) push and pop operations
- Memory ordering: acquire-release semantics

### Lock-Free Queue (Michael & Scott's Algorithm)
- Uses dummy node to simplify edge cases
- CAS operations on head and tail pointers
- Helps other threads advance tail (lock-free helping)
- O(1) enqueue and dequeue operations

### Lock-Free Hash Table
- Separate chaining with lock-free linked lists
- Atomic operations at bucket level
- Handles collisions with linked list chains
- O(1) average case for insert/find/remove

## Building

### Requirements
- C++17 compatible compiler (GCC 7+, Clang 5+, MSVC 2017+)
- CMake 3.10 or higher

### Build Instructions

```bash
# Create build directory
mkdir build
cd build

# Configure and build
cmake ..
cmake --build .

# Run tests
./test_lockfree  # Linux/Mac
test_lockfree.exe  # Windows

# Run examples
./example_usage  # Linux/Mac
example_usage.exe  # Windows
```

## Usage

### Lock-Free Stack

```cpp
#include "include/lockfree_stack.hpp"

LockFreeStack<int> stack;

// Push values
stack.push(1);
stack.push(2);
stack.push(3);

// Pop values (LIFO order)
auto val = stack.pop();  // Returns 3
auto val2 = stack.pop(); // Returns 2

// Check if empty
if (stack.empty()) {
    // Stack is empty
}
```

### Lock-Free Queue

```cpp
#include "include/lockfree_queue.hpp"

LockFreeQueue<std::string> queue;

// Enqueue values
queue.enqueue("first");
queue.enqueue("second");
queue.enqueue("third");

// Dequeue values (FIFO order)
auto val = queue.dequeue();  // Returns "first"
auto val2 = queue.dequeue(); // Returns "second"
```

### Lock-Free Hash Table

```cpp
#include "include/lockfree_hash_table.hpp"

LockFreeHashTable<int, std::string> table(16);  // 16 buckets

// Insert key-value pairs
table.insert(1, "one");
table.insert(2, "two");

// Find values
auto value = table.find(1);  // Returns optional containing "one"
if (value.has_value()) {
    std::cout << value.value() << std::endl;
}

// Check existence
if (table.contains(2)) {
    // Key exists
}

// Remove keys
table.remove(1);
```

## Concurrent Usage Example

```cpp
#include "include/lockfree_queue.hpp"
#include <thread>
#include <vector>

LockFreeQueue<int> task_queue;

// Producer thread
std::thread producer([&task_queue]() {
    for (int i = 0; i < 1000; ++i) {
        task_queue.enqueue(i);
    }
});

// Consumer threads
std::vector<std::thread> consumers;
for (int i = 0; i < 4; ++i) {
    consumers.emplace_back([&task_queue]() {
        while (true) {
            auto task = task_queue.dequeue();
            if (!task.has_value()) break;
            // Process task
        }
    });
}

producer.join();
for (auto& t : consumers) {
    t.join();
}
```

## Performance Characteristics

- **Lock-Free Stack**: ~10-50M operations/second (depending on hardware)
- **Lock-Free Queue**: ~5-30M operations/second
- **Lock-Free Hash Table**: ~1-10M operations/second (depends on load factor)

Performance varies based on:
- Number of threads
- Contention level
- Hardware (CPU cache, memory bandwidth)
- Workload characteristics

## Thread Safety

All data structures are **thread-safe** and can be accessed concurrently from multiple threads without external synchronization. However:

- `empty()`, `size()` methods provide snapshots and may be immediately outdated
- Value updates in hash table are not atomic (structure is maintained, but value updates may race)
- Memory ordering guarantees follow C++11 memory model (acquire-release semantics)

## Memory Model

The implementations use C++11 memory ordering:
- **Acquire**: Ensures subsequent reads see effects of operations before release
- **Release**: Ensures previous writes are visible to threads that acquire
- **Relaxed**: Used where ordering guarantees aren't needed

## Limitations

1. **ABA Problem**: The implementations handle ABA in most cases, but complex scenarios may require additional mechanisms (e.g., hazard pointers)
2. **Memory Reclamation**: Uses standard `delete` - for production, consider hazard pointers or epoch-based reclamation
3. **Hash Table Value Updates**: Concurrent value updates may race (structure remains consistent)
4. **Size Operations**: `size()` and `empty()` are approximate snapshots

## Testing

The test suite includes:
- Basic functionality tests
- Concurrent access tests (multiple threads)
- Stress tests (high contention scenarios)
- Performance benchmarks

Run tests with:
```bash
./test_lockfree
```

## Resume Highlights

This project demonstrates:
- ✅ Advanced C++ programming (templates, RAII, move semantics)
- ✅ Concurrency and parallelism (lock-free algorithms, atomic operations)
- ✅ Memory management (smart pointers, memory ordering)
- ✅ Algorithm implementation (CAS-based synchronization)
- ✅ Performance optimization (lock-free design for high throughput)
- ✅ Software engineering (CMake, tests, documentation)

## 📄 License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## 🤝 Contributing

Contributions, issues, and feature requests are welcome! Feel free to check the [issues page](../../issues).

## 📚 References

- Treiber, R. K. (1986). Systems programming: Coping with parallelism
- Michael, M. M., & Scott, M. L. (1996). Simple, fast, and practical non-blocking and blocking concurrent queue algorithms
- Herlihy, M., & Shavit, N. (2012). The Art of Multiprocessor Programming

---

⭐ If you find this project useful, please consider giving it a star!

## References

- Treiber, R. K. (1986). Systems programming: Coping with parallelism
- Michael, M. M., & Scott, M. L. (1996). Simple, fast, and practical non-blocking and blocking concurrent queue algorithms
- Herlihy, M., & Shavit, N. (2012). The Art of Multiprocessor Programming

