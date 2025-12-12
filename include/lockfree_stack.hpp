#pragma once

#include <atomic>
#include <memory>
#include <optional>

/**
 * Lock-free stack implementation using atomic operations
 * Based on Treiber's algorithm
 * 
 * Thread-safe: Multiple threads can push/pop concurrently
 * Memory-safe: Uses smart pointers for automatic memory management
 */
template<typename T>
class LockFreeStack {
private:
    struct Node {
        std::shared_ptr<T> data;
        Node* next;
        
        Node(const T& value) : data(std::make_shared<T>(value)), next(nullptr) {}
        Node(T&& value) : data(std::make_shared<T>(std::move(value))), next(nullptr) {}
    };
    
    std::atomic<Node*> head_;
    
public:
    LockFreeStack() : head_(nullptr) {}
    
    ~LockFreeStack() {
        // Clean up remaining nodes
        while (pop().has_value()) {}
    }
    
    // Non-copyable, non-movable
    LockFreeStack(const LockFreeStack&) = delete;
    LockFreeStack& operator=(const LockFreeStack&) = delete;
    
    /**
     * Push a value onto the stack
     * @param value The value to push
     */
    void push(const T& value) {
        Node* new_node = new Node(value);
        new_node->next = head_.load(std::memory_order_relaxed);
        
        // CAS loop: try to update head atomically
        while (!head_.compare_exchange_weak(
            new_node->next, 
            new_node,
            std::memory_order_release,
            std::memory_order_relaxed
        )) {
            // Retry if CAS failed
        }
    }
    
    /**
     * Push a value onto the stack (move semantics)
     */
    void push(T&& value) {
        Node* new_node = new Node(std::move(value));
        new_node->next = head_.load(std::memory_order_relaxed);
        
        while (!head_.compare_exchange_weak(
            new_node->next,
            new_node,
            std::memory_order_release,
            std::memory_order_relaxed
        )) {}
    }
    
    /**
     * Pop a value from the stack
     * @return Optional containing the value if stack is not empty
     */
    std::optional<T> pop() {
        Node* old_head = head_.load(std::memory_order_acquire);
        
        while (old_head != nullptr) {
            if (head_.compare_exchange_weak(
                old_head,
                old_head->next,
                std::memory_order_release,
                std::memory_order_acquire
            )) {
                // Successfully popped
                T result = *old_head->data;
                delete old_head;
                return result;
            }
            // CAS failed, retry with updated head
            old_head = head_.load(std::memory_order_acquire);
        }
        
        return std::nullopt; // Stack is empty
    }
    
    /**
     * Check if stack is empty
     * Note: This is a snapshot - stack may change immediately after
     */
    bool empty() const {
        return head_.load(std::memory_order_acquire) == nullptr;
    }
    
    /**
     * Get approximate size (not thread-safe snapshot)
     */
    size_t size() const {
        size_t count = 0;
        Node* current = head_.load(std::memory_order_acquire);
        while (current != nullptr) {
            count++;
            current = current->next;
        }
        return count;
    }
};

