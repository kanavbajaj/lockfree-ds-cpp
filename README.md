# Lock-Free Data Structures Library

[![C++17](https://img.shields.io/badge/C++-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)
[![CMake](https://img.shields.io/badge/build-CMake-brightgreen.svg)](https://cmake.org/)

A high-performance implementation of lock-free data structures using atomic operations and modern C++17 features. This project demonstrates advanced concurrency programming techniques suitable for multi-threaded, high-performance applications.

## 🚀 Features

- **Lock-Free Stack**: Treiber's algorithm implementation
- **Lock-Free Queue**: Michael & Scott's algorithm implementation  
- **Lock-Free Hash Table**: Separate chaining with Harris-Michael lock-free lists
- **Thread-Safe**: All operations are safe for concurrent access
- **Modern C++**: Uses C++17 features (std::atomic, std::optional, smart pointers)
- **Safe Memory Reclamation**: Hazard pointers, so no thread frees a node another thread is reading

## Features

- **Lock-Free Stack**: Treiber's algorithm implementation
- **Lock-Free Queue**: Michael & Scott's algorithm implementation  
- **Lock-Free Hash Table**: Separate chaining with Harris-Michael lock-free lists
- **Thread-Safe**: All operations are safe for concurrent access
- **Modern C++**: Uses C++17 features (std::atomic, std::optional, smart pointers)
- **Safe Memory Reclamation**: Hazard pointers, so no thread frees a node another thread is reading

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
- Separate chaining; each bucket is a Harris-Michael lock-free linked list
- Remove marks a node's next pointer first (logical delete), then unlinks it (physical delete); searches help unlink marked nodes
- New keys go in at the bucket head, only after searching the chain, so a key is stored once
- Values sit behind an atomic pointer, so an update swaps in a new value instead of overwriting one a reader may be copying
- O(1) average case for insert/find/remove

### Memory Reclamation (Hazard Pointers)
A lock-free structure cannot simply `delete` a node it removed: another thread may have read the pointer a moment earlier and still be about to use it. All three structures use hazard pointers (`include/hazard_pointers.hpp`):
- Before reading a shared node, a thread publishes the node's address in one of its hazard pointer slots, then re-reads the shared pointer to check the node is still reachable
- A thread that removes a node retires it to its own list instead of deleting it
- When that list grows, the thread deletes only the retired nodes that no thread has published
- This also prevents ABA: a node a thread protects cannot be freed, so its address cannot be reused by a new node while the thread's CAS expects it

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

The structures have not been benchmarked yet. The stack stress test prints a rough throughput figure for the machine it runs on.

Performance varies based on:
- Number of threads
- Contention level
- Hardware (CPU cache, memory bandwidth)
- Workload characteristics

## Thread Safety

All data structures are **thread-safe** and can be accessed concurrently from multiple threads without external synchronization. However:

- `empty()` provides a snapshot and may be immediately outdated
- `size()` walks the nodes without hazard pointers, so only call it while no other thread is removing elements
- Hash table value updates swap the value pointer atomically, so a reader sees either the old or the new value
- Memory ordering guarantees follow C++11 memory model (acquire-release semantics, plus sequentially consistent operations for hazard pointers)

## Memory Model

The implementations use C++11 memory ordering:
- **Acquire**: Ensures subsequent reads see effects of operations before release
- **Release**: Ensures previous writes are visible to threads that acquire
- **Relaxed**: Used where ordering guarantees aren't needed
- **Sequentially consistent**: Used to publish and check hazard pointers, so a thread either sees that a node was removed or the remover sees its hazard pointer

## Limitations

1. **Fixed Hash Table Size**: The bucket count is set at construction; the table does not resize
2. **Hazard Pointer Slots**: Each thread has 4 hazard pointer slots, shared by all structures it uses
3. **Retired Memory**: Removed nodes are freed in batches, so memory is returned a little later than with plain `delete`; leftovers are freed at program exit
4. **Size Operations**: `size()` is only safe while no other thread removes elements; `empty()` is a snapshot
5. **Hash Table Updates**: An update that races with a remove of the same key is retried, so the value is never lost, but the update is not a single atomic step with respect to that remove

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

Run them under AddressSanitizer (use-after-free, leaks) or ThreadSanitizer (data races), on GCC or Clang:
```bash
cmake -B build-asan -DCMAKE_BUILD_TYPE=Debug -DLOCKFREE_SANITIZER=address
cmake --build build-asan
cd build-asan && ctest --output-on-failure --repeat until-fail:20
```
Use `-DLOCKFREE_SANITIZER=thread` for ThreadSanitizer. CI runs both.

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

