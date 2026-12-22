#include "../include/lockfree_stack.hpp"
#include "../include/lockfree_queue.hpp"
#include "../include/lockfree_hash_table.hpp"
#include <thread>
#include <vector>
#include <iostream>
#include <chrono>
#include <cassert>
#include <unordered_set>
#include <string>
#include <cstdlib>
#include <random>

using namespace std::chrono;

// Like assert(), but also checks in Release builds (CI builds Release)
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::cerr << "CHECK failed: " #cond " at " << __FILE__ << ":" \
                      << __LINE__ << "\n";                                 \
            std::abort();                                                  \
        }                                                                  \
    } while (0)

// Test basic stack operations
void test_stack_basic() {
    std::cout << "Testing LockFreeStack basic operations...\n";
    
    LockFreeStack<int> stack;
    
    CHECK(stack.empty());
    CHECK(stack.size() == 0);
    
    stack.push(1);
    stack.push(2);
    stack.push(3);
    
    CHECK(!stack.empty());
    CHECK(stack.size() == 3);
    
    auto val3 = stack.pop();
    CHECK(val3.has_value() && val3.value() == 3);
    
    auto val2 = stack.pop();
    CHECK(val2.has_value() && val2.value() == 2);
    
    auto val1 = stack.pop();
    CHECK(val1.has_value() && val1.value() == 1);
    
    CHECK(stack.empty());
    
    auto none = stack.pop();
    CHECK(!none.has_value());
    
    std::cout << "✓ Stack basic operations passed\n";
}

// Test basic queue operations
void test_queue_basic() {
    std::cout << "Testing LockFreeQueue basic operations...\n";
    
    LockFreeQueue<int> queue;
    
    CHECK(queue.empty());
    
    queue.enqueue(1);
    queue.enqueue(2);
    queue.enqueue(3);
    
    CHECK(!queue.empty());
    
    auto val1 = queue.dequeue();
    CHECK(val1.has_value() && val1.value() == 1);
    
    auto val2 = queue.dequeue();
    CHECK(val2.has_value() && val2.value() == 2);
    
    auto val3 = queue.dequeue();
    CHECK(val3.has_value() && val3.value() == 3);
    
    CHECK(queue.empty());
    
    auto none = queue.dequeue();
    CHECK(!none.has_value());
    
    std::cout << "✓ Queue basic operations passed\n";
}

// Test basic hash table operations
void test_hash_table_basic() {
    std::cout << "Testing LockFreeHashTable basic operations...\n";
    
    LockFreeHashTable<int, std::string> table;
    
    CHECK(table.empty());
    CHECK(table.size() == 0);
    
    bool inserted1 = table.insert(1, "one");
    CHECK(inserted1);
    CHECK(table.size() == 1);
    
    bool inserted2 = table.insert(2, "two");
    CHECK(inserted2);
    
    auto val1 = table.find(1);
    CHECK(val1.has_value() && val1.value() == "one");
    
    auto val2 = table.find(2);
    CHECK(val2.has_value() && val2.value() == "two");
    
    bool updated = table.insert(1, "ONE");
    CHECK(!updated); // Should return false for update
    
    val1 = table.find(1);
    CHECK(val1.has_value() && val1.value() == "ONE");
    
    bool removed = table.remove(2);
    CHECK(removed);
    CHECK(!table.contains(2));
    
    CHECK(table.size() == 1);
    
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

// insert(const&) used to add a second node for a key that already existed
void test_hash_table_duplicate_insert() {
    std::cout << "Testing LockFreeHashTable duplicate key insert...\n";
    
    LockFreeHashTable<int, std::string> table;
    const int key = 7;
    const std::string first = "first";
    const std::string second = "second";
    
    CHECK(table.insert(key, first));
    CHECK(!table.insert(key, second)); // Update, not a second node
    CHECK(table.size() == 1);
    CHECK(table.find(key).value() == "second");
    CHECK(table.remove(key));
    CHECK(!table.contains(key));
    CHECK(table.empty());
    
    std::cout << "✓ Hash table duplicate key insert passed\n";
}

// Stack: every pushed value is popped exactly once (nothing lost or duplicated)
void test_stack_stress_conservation() {
    std::cout << "Running stack stress test (value conservation)...\n";
    
    LockFreeStack<int> stack;
    const int num_threads = 8;
    const int ops_per_thread = 20000;
    std::vector<std::thread> threads;
    std::vector<std::vector<int>> popped(num_threads);
    
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&stack, &popped, i]() {
            for (int j = 0; j < ops_per_thread; ++j) {
                stack.push(i * ops_per_thread + j);
                if (auto val = stack.pop()) {
                    popped[i].push_back(*val);
                }
            }
        });
    }
    for (auto& t : threads) {
        t.join();
    }
    
    std::vector<int> seen(num_threads * ops_per_thread, 0);
    for (auto& list : popped) {
        for (int v : list) seen[v]++;
    }
    while (auto val = stack.pop()) {
        seen[*val]++;
    }
    for (int count : seen) {
        CHECK(count == 1);
    }
    
    std::cout << "✓ Stack stress test passed\n";
}

// Queue: nothing lost or duplicated, and each producer's values stay in order
void test_queue_stress() {
    std::cout << "Running queue stress test (conservation and FIFO order)...\n";
    
    LockFreeQueue<int> queue;
    const int num_producers = 4;
    const int num_consumers = 4;
    const int per_producer = 20000;
    const int total = num_producers * per_producer;
    
    std::atomic<int> consumed{0};
    std::vector<std::vector<int>> received(num_consumers);
    std::vector<std::thread> threads;
    
    for (int p = 0; p < num_producers; ++p) {
        threads.emplace_back([&queue, p]() {
            for (int j = 0; j < per_producer; ++j) {
                queue.enqueue(p * per_producer + j);
            }
        });
    }
    for (int c = 0; c < num_consumers; ++c) {
        threads.emplace_back([&queue, &consumed, &received, c]() {
            while (consumed.load() < total) {
                if (auto val = queue.dequeue()) {
                    received[c].push_back(*val);
                    consumed.fetch_add(1);
                }
            }
        });
    }
    for (auto& t : threads) {
        t.join();
    }
    
    CHECK(queue.empty());
    std::vector<int> seen(total, 0);
    for (auto& list : received) {
        std::vector<int> last(num_producers, -1);
        for (int v : list) {
            seen[v]++;
            int producer = v / per_producer;
            CHECK(v > last[producer]); // FIFO per producer, seen by one consumer
            last[producer] = v;
        }
    }
    for (int count : seen) {
        CHECK(count == 1);
    }
    
    std::cout << "✓ Queue stress test passed\n";
}

// Hash table: many threads insert the same keys; each key must exist once
void test_hash_table_concurrent_same_keys() {
    std::cout << "Testing LockFreeHashTable concurrent inserts of the same keys...\n";
    
    LockFreeHashTable<int, int> table(8);
    const int num_threads = 8;
    const int num_keys = 2000;
    std::atomic<int> new_inserts{0};
    std::vector<std::thread> threads;
    
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&table, &new_inserts, i]() {
            for (int k = 0; k < num_keys; ++k) {
                const int key = k;
                const int value = i;
                if (table.insert(key, value)) {
                    new_inserts.fetch_add(1);
                }
            }
        });
    }
    for (auto& t : threads) {
        t.join();
    }
    
    CHECK(new_inserts.load() == num_keys);
    CHECK(table.size() == static_cast<size_t>(num_keys));
    for (int k = 0; k < num_keys; ++k) {
        CHECK(table.contains(k));
    }
    
    std::cout << "✓ Hash table same-key inserts passed\n";
}

// Hash table: mixed insert/update/remove/find on a few keys and buckets,
// so chains are short and contention is high
void test_hash_table_stress(size_t bucket_count) {
    std::cout << "Running hash table stress test (" << bucket_count << " buckets)...\n";
    
    LockFreeHashTable<int, std::string> table(bucket_count);
    const int num_threads = 8;
    const int ops_per_thread = 20000;
    const int num_keys = 32;
    std::vector<std::thread> threads;
    
    for (int i = 0; i < num_threads; ++i) {
        threads.emplace_back([&table, i]() {
            std::mt19937 rng(1234 + i);
            for (int j = 0; j < ops_per_thread; ++j) {
                int key = static_cast<int>(rng() % num_keys);
                switch (rng() % 3) {
                    case 0:
                        table.insert(key, std::to_string(key) + ":" + std::to_string(i));
                        break;
                    case 1:
                        table.remove(key);
                        break;
                    default:
                        if (auto val = table.find(key)) {
                            // Value always belongs to its own key
                            CHECK(val->substr(0, val->find(':')) == std::to_string(key));
                        }
                        break;
                }
            }
        });
    }
    for (auto& t : threads) {
        t.join();
    }
    
    // After the threads finish each key is present at most once
    CHECK(table.size() <= static_cast<size_t>(num_keys));
    size_t present = 0;
    for (int k = 0; k < num_keys; ++k) {
        if (table.contains(k)) present++;
    }
    CHECK(present == table.size());
    
    std::cout << "✓ Hash table stress test passed\n";
}

int main() {
    std::cout << "=== Lock-Free Data Structures Test Suite ===\n\n";
    
    try {
        test_stack_basic();
        test_queue_basic();
        test_hash_table_basic();
        test_hash_table_duplicate_insert();
        
        std::cout << "\n";
        test_stack_concurrent();
        test_queue_concurrent();
        test_hash_table_concurrent();
        
        std::cout << "\n";
        test_stress();
        test_stack_stress_conservation();
        test_queue_stress();
        test_hash_table_concurrent_same_keys();
        test_hash_table_stress(1);
        test_hash_table_stress(16);
        
        std::cout << "\n=== All tests passed! ===\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << "\n";
        return 1;
    }
}

