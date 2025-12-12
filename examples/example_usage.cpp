#include "../include/lockfree_stack.hpp"
#include "../include/lockfree_queue.hpp"
#include "../include/lockfree_hash_table.hpp"
#include <iostream>
#include <thread>
#include <vector>
#include <string>

// Example: Using lock-free stack for producer-consumer pattern
void example_stack() {
    std::cout << "=== Lock-Free Stack Example ===\n";
    
    LockFreeStack<int> stack;
    
    // Producer thread
    std::thread producer([&stack]() {
        for (int i = 0; i < 10; ++i) {
            stack.push(i);
            std::cout << "Pushed: " << i << "\n";
        }
    });
    
    // Consumer thread
    std::thread consumer([&stack]() {
        for (int i = 0; i < 10; ++i) {
            auto val = stack.pop();
            if (val.has_value()) {
                std::cout << "Popped: " << val.value() << "\n";
            }
        }
    });
    
    producer.join();
    consumer.join();
    
    std::cout << "\n";
}

// Example: Using lock-free queue for task queue
void example_queue() {
    std::cout << "=== Lock-Free Queue Example ===\n";
    
    LockFreeQueue<std::string> task_queue;
    
    // Producer: Add tasks
    std::thread producer([&task_queue]() {
        std::vector<std::string> tasks = {"Task1", "Task2", "Task3", "Task4", "Task5"};
        for (const auto& task : tasks) {
            task_queue.enqueue(task);
            std::cout << "Enqueued: " << task << "\n";
        }
    });
    
    // Consumer: Process tasks
    std::thread consumer([&task_queue]() {
        for (int i = 0; i < 5; ++i) {
            auto task = task_queue.dequeue();
            if (task.has_value()) {
                std::cout << "Processing: " << task.value() << "\n";
            }
        }
    });
    
    producer.join();
    consumer.join();
    
    std::cout << "\n";
}

// Example: Using lock-free hash table for concurrent cache
void example_hash_table() {
    std::cout << "=== Lock-Free Hash Table Example ===\n";
    
    LockFreeHashTable<int, std::string> cache;
    
    // Multiple threads accessing cache concurrently
    std::vector<std::thread> threads;
    
    // Writer threads
    for (int i = 0; i < 3; ++i) {
        threads.emplace_back([&cache, i]() {
            for (int j = 0; j < 5; ++j) {
                int key = i * 5 + j;
                std::string value = "Value" + std::to_string(key);
                cache.insert(key, value);
                std::cout << "Thread " << i << " inserted: " << key << " -> " << value << "\n";
            }
        });
    }
    
    // Reader threads
    for (int i = 0; i < 2; ++i) {
        threads.emplace_back([&cache, i]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            for (int j = 0; j < 5; ++j) {
                auto val = cache.find(j);
                if (val.has_value()) {
                    std::cout << "Thread " << (i + 3) << " found: " << j << " -> " << val.value() << "\n";
                }
            }
        });
    }
    
    for (auto& t : threads) {
        t.join();
    }
    
    std::cout << "Final cache size: " << cache.size() << "\n";
    std::cout << "\n";
}

int main() {
    example_stack();
    example_queue();
    example_hash_table();
    
    return 0;
}

