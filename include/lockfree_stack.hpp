#pragma once

#include <atomic>
#include <memory>
#include <optional>

#include "hazard_pointers.hpp"

/**
 * Lock-free stack implementation using atomic operations
 * Based on Treiber's algorithm
 * 
 * Thread-safe: Multiple threads can push/pop concurrently
 * Memory reclamation: popped nodes are retired through hazard pointers
 * (see hazard_pointers.hpp), so a node is never freed while another thread
 * may still read it. This also rules out ABA on head_: a node a thread has
 * protected cannot be freed, so its address cannot come back as a new node.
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
        // No other thread may use the stack while it is destroyed,
        // so the remaining nodes can be deleted directly.
        Node* current = head_.load(std::memory_order_relaxed);
        while (current != nullptr) {
            Node* next = current->next;
            delete current;
            current = next;
        }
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
        auto& hazards = lockfree_detail::this_thread_hazards();
        
        while (true) {
            // Publish old_head before reading old_head->next, so no other
            // thread can free it while we look at it.
            Node* old_head = hazards.protect(0, head_);
            if (old_head == nullptr) {
                hazards.clear(0);
                return std::nullopt; // Stack is empty
            }
            
            Node* next = old_head->next;
            if (head_.compare_exchange_strong(
                old_head,
                next,
                std::memory_order_acquire,
                std::memory_order_relaxed
            )) {
                // Successfully popped: only this thread reads the data now,
                // other threads may still read old_head->next until they
                // drop their hazard pointer, so retire instead of delete.
                hazards.clear(0);
                T result = std::move(*old_head->data);
                lockfree_detail::retire(old_head);
                return result;
            }
            // CAS failed, another thread changed head; retry
        }
    }
    
    /**
     * Check if stack is empty
     * Note: This is a snapshot - stack may change immediately after
     */
    bool empty() const {
        return head_.load(std::memory_order_acquire) == nullptr;
    }
    
    /**
     * Get size. Walks the nodes without protecting them, so only call it
     * while no other thread is popping.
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

