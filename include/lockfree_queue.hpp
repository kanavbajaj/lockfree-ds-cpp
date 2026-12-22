#pragma once

#include <atomic>
#include <memory>
#include <optional>

#include "hazard_pointers.hpp"

/**
 * Lock-free queue implementation using atomic operations
 * Based on Michael & Scott's algorithm
 * 
 * Thread-safe: Multiple threads can enqueue/dequeue concurrently
 * Uses dummy node to simplify edge cases
 * Memory reclamation: dequeued dummy nodes are retired through hazard
 * pointers (see hazard_pointers.hpp), following Michael's 2004 paper, so no
 * thread frees a node another thread is still reading, and the CASes on
 * head_, tail_ and next cannot be fooled by ABA.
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
    
    void enqueue_node(Node* new_node) {
        auto& hazards = lockfree_detail::this_thread_hazards();
        
        while (true) {
            // Protect tail before touching tail->next. While tail_ still
            // points to it, the node has not been dequeued and retired.
            Node* tail = hazards.protect(0, tail_);
            Node* next = tail->next.load(std::memory_order_acquire);
            
            if (tail != tail_.load(std::memory_order_acquire)) {
                continue;
            }
            
            if (next != nullptr) {
                // Tail is lagging behind: help advance it, then retry
                tail_.compare_exchange_strong(
                    tail,
                    next,
                    std::memory_order_release,
                    std::memory_order_relaxed
                );
                continue;
            }
            
            // Try to link the new node after the last node
            if (tail->next.compare_exchange_strong(
                next,
                new_node,
                std::memory_order_release,
                std::memory_order_relaxed
            )) {
                // Try to swing tail to the new node (another thread may help)
                tail_.compare_exchange_strong(
                    tail,
                    new_node,
                    std::memory_order_release,
                    std::memory_order_relaxed
                );
                hazards.clear(0);
                return;
            }
        }
    }
    
public:
    LockFreeQueue() {
        // Create dummy node
        Node* dummy = new Node();
        head_.store(dummy);
        tail_.store(dummy);
    }
    
    ~LockFreeQueue() {
        // No other thread may use the queue while it is destroyed,
        // so the dummy and remaining nodes can be deleted directly.
        Node* current = head_.load(std::memory_order_relaxed);
        while (current != nullptr) {
            Node* next = current->next.load(std::memory_order_relaxed);
            delete current;
            current = next;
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
        enqueue_node(new Node(value));
    }
    
    /**
     * Enqueue a value (move semantics)
     */
    void enqueue(T&& value) {
        enqueue_node(new Node(std::move(value)));
    }
    
    /**
     * Dequeue a value from the queue
     * @return Optional containing the value if queue is not empty
     */
    std::optional<T> dequeue() {
        auto& hazards = lockfree_detail::this_thread_hazards();
        
        while (true) {
            Node* head = hazards.protect(0, head_);
            Node* tail = tail_.load(std::memory_order_acquire);
            Node* next = head->next.load(std::memory_order_acquire);
            hazards.set(1, next);
            
            // If head_ still points to head, next is still linked behind it,
            // so it has not been retired and our hazard pointer protects it.
            if (head != head_.load(std::memory_order_seq_cst)) {
                continue;
            }
            
            if (next == nullptr) {
                hazards.clear_all();
                return std::nullopt; // Queue is empty
            }
            
            if (head == tail) {
                // Tail is lagging behind: help advance it, then retry
                tail_.compare_exchange_strong(
                    tail,
                    next,
                    std::memory_order_release,
                    std::memory_order_relaxed
                );
                continue;
            }
            
            // Try to advance head; next becomes the new dummy node
            if (head_.compare_exchange_strong(
                head,
                next,
                std::memory_order_acq_rel,
                std::memory_order_relaxed
            )) {
                // Only the thread that wins this CAS reads next->data, and
                // next is still protected by our hazard pointer.
                T result = std::move(*next->data);
                hazards.clear_all();
                lockfree_detail::retire(head); // Old dummy node
                return result;
            }
        }
    }
    
    /**
     * Check if queue is empty
     * Note: This is a snapshot - queue may change immediately after
     */
    bool empty() const {
        auto& hazards = lockfree_detail::this_thread_hazards();
        Node* head = hazards.protect(0, head_);
        bool is_empty = head->next.load(std::memory_order_acquire) == nullptr;
        hazards.clear(0);
        return is_empty;
    }
    
    /**
     * Get size. Walks the nodes without protecting them, so only call it
     * while no other thread is dequeuing.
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

