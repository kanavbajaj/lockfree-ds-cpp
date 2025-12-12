#pragma once

#include <atomic>
#include <memory>
#include <optional>

/**
 * Lock-free queue implementation using atomic operations
 * Based on Michael & Scott's algorithm
 * 
 * Thread-safe: Multiple threads can enqueue/dequeue concurrently
 * Uses dummy node to simplify edge cases
 */
template<typename T>
class LockFreeQueue {
private:
    struct Node {
        std::atomic<Node*> next;
        std::shared_ptr<T> data;
        
        Node() : next(nullptr), data(nullptr) {}
        Node(const T& value) : next(nullptr), data(std::make_shared<T>(value)) {}
        Node(T&& value) : next(nullptr), data(std::make_shared<T>(std::move(value))) {}
    };
    
    std::atomic<Node*> head_;
    std::atomic<Node*> tail_;
    
public:
    LockFreeQueue() {
        // Create dummy node
        Node* dummy = new Node();
        head_.store(dummy);
        tail_.store(dummy);
    }
    
    ~LockFreeQueue() {
        // Clean up remaining nodes
        while (dequeue().has_value()) {}
        Node* dummy = head_.load();
        if (dummy) {
            delete dummy;
        }
    }
    
    // Non-copyable, non-movable
    LockFreeQueue(const LockFreeQueue&) = delete;
    LockFreeQueue& operator=(const LockFreeQueue&) = delete;
    
    /**
     * Enqueue a value into the queue
     * @param value The value to enqueue
     */
    void enqueue(const T& value) {
        Node* new_node = new Node(value);
        Node* prev_tail;
        
        while (true) {
            prev_tail = tail_.load(std::memory_order_acquire);
            Node* next = prev_tail->next.load(std::memory_order_acquire);
            
            // Check if tail is still valid
            if (prev_tail == tail_.load(std::memory_order_acquire)) {
                if (next == nullptr) {
                    // Try to link new node
                    if (prev_tail->next.compare_exchange_weak(
                        next,
                        new_node,
                        std::memory_order_release,
                        std::memory_order_relaxed
                    )) {
                        break; // Successfully linked
                    }
                } else {
                    // Help advance tail (queue is not empty)
                    tail_.compare_exchange_weak(
                        prev_tail,
                        next,
                        std::memory_order_release,
                        std::memory_order_relaxed
                    );
                }
            }
        }
        
        // Try to advance tail
        tail_.compare_exchange_weak(
            prev_tail,
            new_node,
            std::memory_order_release,
            std::memory_order_relaxed
        );
    }
    
    /**
     * Enqueue a value (move semantics)
     */
    void enqueue(T&& value) {
        Node* new_node = new Node(std::move(value));
        Node* prev_tail;
        
        while (true) {
            prev_tail = tail_.load(std::memory_order_acquire);
            Node* next = prev_tail->next.load(std::memory_order_acquire);
            
            if (prev_tail == tail_.load(std::memory_order_acquire)) {
                if (next == nullptr) {
                    if (prev_tail->next.compare_exchange_weak(
                        next,
                        new_node,
                        std::memory_order_release,
                        std::memory_order_relaxed
                    )) {
                        break;
                    }
                } else {
                    tail_.compare_exchange_weak(
                        prev_tail,
                        next,
                        std::memory_order_release,
                        std::memory_order_relaxed
                    );
                }
            }
        }
        
        tail_.compare_exchange_weak(
            prev_tail,
            new_node,
            std::memory_order_release,
            std::memory_order_relaxed
        );
    }
    
    /**
     * Dequeue a value from the queue
     * @return Optional containing the value if queue is not empty
     */
    std::optional<T> dequeue() {
        Node* head;
        
        while (true) {
            head = head_.load(std::memory_order_acquire);
            Node* tail = tail_.load(std::memory_order_acquire);
            Node* next = head->next.load(std::memory_order_acquire);
            
            // Check if head is still valid
            if (head == head_.load(std::memory_order_acquire)) {
                if (head == tail) {
                    // Queue might be empty
                    if (next == nullptr) {
                        return std::nullopt; // Queue is empty
                    }
                    // Help advance tail
                    tail_.compare_exchange_weak(
                        tail,
                        next,
                        std::memory_order_release,
                        std::memory_order_relaxed
                    );
                } else {
                    // Read data before CAS (next is not null)
                    if (next == nullptr) {
                        continue; // Retry
                    }
                    
                    T result = *next->data;
                    
                    // Try to advance head
                    if (head_.compare_exchange_weak(
                        head,
                        next,
                        std::memory_order_release,
                        std::memory_order_relaxed
                    )) {
                        delete head; // Delete old dummy node
                        return result;
                    }
                }
            }
        }
    }
    
    /**
     * Check if queue is empty
     * Note: This is a snapshot - queue may change immediately after
     */
    bool empty() const {
        Node* head = head_.load(std::memory_order_acquire);
        Node* tail = tail_.load(std::memory_order_acquire);
        return head == tail && head->next.load(std::memory_order_acquire) == nullptr;
    }
    
    /**
     * Get approximate size (not thread-safe snapshot)
     */
    size_t size() const {
        size_t count = 0;
        Node* current = head_.load(std::memory_order_acquire);
        Node* tail = tail_.load(std::memory_order_acquire);
        
        while (current != tail) {
            count++;
            Node* next = current->next.load(std::memory_order_acquire);
            if (next == nullptr) break;
            current = next;
        }
        return count;
    }
};

