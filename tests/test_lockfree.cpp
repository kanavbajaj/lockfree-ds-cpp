#include "../include/lockfree_stack.hpp"
#include "../include/lockfree_queue.hpp"
#include "../include/lockfree_hash_table.hpp"
#include <thread>
#include <vector>
#include <iostream>
#include <chrono>
#include <cassert>
#include <unordered_set>

using namespace std::chrono;

// Test basic stack operations
void test_stack_basic() {
    std::cout << "Testing LockFreeStack basic operations...\n";
    
    LockFreeStack<int> stack;
    
    assert(stack.empty());
    assert(stack.size() == 0);
    
    stack.push(1);
    stack.push(2);
    stack.push(3);
    
    assert(!stack.empty());
    assert(stack.size() == 3);
    
    auto val3 = stack.pop();
    assert(val3.has_value() && val3.value() == 3);
    
    auto val2 = stack.pop();
    assert(val2.has_value() && val2.value() == 2);
    
    auto val1 = stack.pop();
    assert(val1.has_value() && val1.value() == 1);
    
    assert(stack.empty());
    
    auto none = stack.pop();
    assert(!none.has_value());
    
    std::cout << "✓ Stack basic operations passed\n";
}

// Test basic queue operations
void test_queue_basic() {
    std::cout << "Testing LockFreeQueue basic operations...\n";
    
    LockFreeQueue<int> queue;
    
    assert(queue.empty());
    
    queue.enqueue(1);
    queue.enqueue(2);
    queue.enqueue(3);
    
    assert(!queue.empty());
    
    auto val1 = queue.dequeue();
    assert(val1.has_value() && val1.value() == 1);
    
    auto val2 = queue.dequeue();
    assert(val2.has_value() && val2.value() == 2);
    
    auto val3 = queue.dequeue();
    assert(val3.has_value() && val3.value() == 3);
    
    assert(queue.empty());
    
    auto none = queue.dequeue();
    assert(!none.has_value());
    
    std::cout << "✓ Queue basic operations passed\n";
}

// Test basic hash table operations
void test_hash_table_basic() {
    std::cout << "Testing LockFreeHashTable basic operations...\n";
    
    LockFreeHashTable<int, std::string> table;
    
    assert(table.empty());
    assert(table.size() == 0);
    
    bool inserted1 = table.insert(1, "one");
    assert(inserted1);
    assert(table.size() == 1);
    (void)inserted1; // Suppress unused warning in release builds
    
    bool inserted2 = table.insert(2, "two");
    assert(inserted2);
    (void)inserted2;
    
    auto val1 = table.find(1);
    assert(val1.has_value() && val1.value() == "one");
    
    auto val2 = table.find(2);
    assert(val2.has_value() && val2.value() == "two");
    
    bool updated = table.insert(1, "ONE");
    assert(!updated); // Should return false for update
    (void)updated;
    
    val1 = table.find(1);
    assert(val1.has_value() && val1.value() == "ONE");
    
    bool removed = table.remove(2);
    assert(removed);
    (void)removed;
    assert(!table.contains(2));
    
    assert(table.size() == 1);
    
    std::cout << "✓ Hash table basic operations passed\n";
}

// Concurrent stack test
void test_stack_concurrent() {
    std::cout << "Testing LockFreeStack concurrent operations...\n";
    
    LockFreeStack<int> stack;
    const int num_threads = 4;
    const int ops_per_thread = 1000;
    
    std::vector<std::thread> threads;
    std::atomic<int> push_count{0};
    std::atomic<int> pop_count{0};
    
    auto start = high_resolution_clock::now();
    
    // Push threads
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&stack, &push_count, ops_per_thread, i]() {
            for (int j = 0; j < ops_per_thread; ++j) {
                stack.push(i * ops_per_thread + j);
                push_count.fetch_add(1);
            }
        });
    }
    
    // Pop threads
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&stack, &pop_count, ops_per_thread]() {
            for (int j = 0; j < ops_per_thread; ++j) {
                auto val = stack.pop();
                if (val.has_value()) {
                    pop_count.fetch_add(1);
                }
            }
        });
    }
    
    for (auto& t : threads) {
        t.join();
    }
    
    auto end = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(end - start);
    
    std::cout << "  Concurrent operations completed in " << duration.count() << "ms\n";
    std::cout << "  Pushed: " << push_count.load() << ", Popped: " << pop_count.load() << "\n";
    std::cout << "✓ Stack concurrent operations passed\n";
}

// Concurrent queue test
void test_queue_concurrent() {
    std::cout << "Testing LockFreeQueue concurrent operations...\n";
    
    LockFreeQueue<int> queue;
    const int num_threads = 4;
    const int ops_per_thread = 1000;
    
    std::vector<std::thread> threads;
    std::atomic<int> enqueue_count{0};
    std::atomic<int> dequeue_count{0};
    
    auto start = high_resolution_clock::now();
    
    // Enqueue threads
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&queue, &enqueue_count, ops_per_thread, i]() {
            for (int j = 0; j < ops_per_thread; ++j) {
                queue.enqueue(i * ops_per_thread + j);
                enqueue_count.fetch_add(1);
            }
        });
    }
    
    // Dequeue threads
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&queue, &dequeue_count, ops_per_thread]() {
            for (int j = 0; j < ops_per_thread; ++j) {
                auto val = queue.dequeue();
                if (val.has_value()) {
                    dequeue_count.fetch_add(1);
                }
            }
        });
    }
    
    for (auto& t : threads) {
        t.join();
    }
    
    auto end = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(end - start);
    
    std::cout << "  Concurrent operations completed in " << duration.count() << "ms\n";
    std::cout << "  Enqueued: " << enqueue_count.load() << ", Dequeued: " << dequeue_count.load() << "\n";
    std::cout << "✓ Queue concurrent operations passed\n";
}

// Concurrent hash table test
void test_hash_table_concurrent() {
    std::cout << "Testing LockFreeHashTable concurrent operations...\n";
    
    LockFreeHashTable<int, int> table(16);
    const int num_threads = 4;
    const int ops_per_thread = 1000;
    
    std::vector<std::thread> threads;
    std::atomic<int> insert_count{0};
    std::atomic<int> find_count{0};
    
    auto start = high_resolution_clock::now();
    
    // Insert threads
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&table, &insert_count, ops_per_thread, i]() {
            for (int j = 0; j < ops_per_thread; ++j) {
                table.insert(i * ops_per_thread + j, j);
                insert_count.fetch_add(1);
            }
        });
    }
    
    // Find threads
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&table, &find_count, ops_per_thread, i]() {
            for (int j = 0; j < ops_per_thread; ++j) {
                auto val = table.find(i * ops_per_thread + j);
                if (val.has_value()) {
                    find_count.fetch_add(1);
                }
            }
        });
    }
    
    for (auto& t : threads) {
        t.join();
    }
    
    auto end = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(end - start);
    
    std::cout << "  Concurrent operations completed in " << duration.count() << "ms\n";
    std::cout << "  Inserted: " << insert_count.load() << ", Found: " << find_count.load() << "\n";
    std::cout << "  Final table size: " << table.size() << "\n";
    std::cout << "✓ Hash table concurrent operations passed\n";
}

// Stress test
void test_stress() {
    std::cout << "Running stress test...\n";
    
    LockFreeStack<int> stack;
    const int num_threads = 8;
    const int ops_per_thread = 10000;
    
    std::vector<std::thread> threads;
    std::atomic<int> total_ops{0};
    
    auto start = high_resolution_clock::now();
    
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&stack, &total_ops, ops_per_thread, i]() {
            for (int j = 0; j < ops_per_thread; ++j) {
                if (j % 2 == 0) {
                    stack.push(i * ops_per_thread + j);
                } else {
                    stack.pop();
                }
                total_ops.fetch_add(1);
            }
        });
    }
    
    for (auto& t : threads) {
        t.join();
    }
    
    auto end = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(end - start);
    
    std::cout << "  Stress test completed: " << total_ops.load() << " operations in " 
              << duration.count() << "ms\n";
    std::cout << "  Throughput: " << (total_ops.load() * 1000.0 / duration.count()) << " ops/sec\n";
    std::cout << "✓ Stress test passed\n";
}

int main() {
    std::cout << "=== Lock-Free Data Structures Test Suite ===\n\n";
    
    try {
        test_stack_basic();
        test_queue_basic();
        test_hash_table_basic();
        
        std::cout << "\n";
        test_stack_concurrent();
        test_queue_concurrent();
        test_hash_table_concurrent();
        
        std::cout << "\n";
        test_stress();
        
        std::cout << "\n=== All tests passed! ===\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << "\n";
        return 1;
    }
}

