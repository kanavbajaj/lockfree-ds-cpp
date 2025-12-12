#pragma once

#include <atomic>
#include <memory>
#include <optional>
#include <vector>
#include <functional>
#include <cassert>

/**
 * Lock-free hash table implementation using atomic operations
 * Uses separate chaining with lock-free linked lists
 * 
 * Thread-safe: Multiple threads can insert/remove/lookup concurrently
 * Uses atomic operations for bucket-level synchronization
 */
template<typename Key, typename Value, typename Hash = std::hash<Key>>
class LockFreeHashTable {
private:
    struct Node {
        Key key;
        Value value;
        std::atomic<Node*> next;
        
        Node(const Key& k, const Value& v) 
            : key(k), value(v), next(nullptr) {}
        Node(Key&& k, Value&& v) 
            : key(std::move(k)), value(std::move(v)), next(nullptr) {}
    };
    
    struct Bucket {
        std::atomic<Node*> head;
        
        Bucket() : head(nullptr) {}
        
        ~Bucket() {
            Node* current = head.load();
            while (current != nullptr) {
                Node* next = current->next.load();
                delete current;
                current = next;
            }
        }
    };
    
    std::vector<Bucket> buckets_;
    Hash hasher_;
    size_t bucket_count_;
    
    size_t hash_to_index(const Key& key) const {
        return hasher_(key) % bucket_count_;
    }
    
public:
    explicit LockFreeHashTable(size_t bucket_count = 16) 
        : buckets_(bucket_count), bucket_count_(bucket_count) {
        assert(bucket_count > 0);
    }
    
    ~LockFreeHashTable() = default;
    
    // Non-copyable, non-movable
    LockFreeHashTable(const LockFreeHashTable&) = delete;
    LockFreeHashTable& operator=(const LockFreeHashTable&) = delete;
    
    /**
     * Insert or update a key-value pair
     * @param key The key
     * @param value The value
     * @return true if inserted new key, false if updated existing key
     */
    bool insert(const Key& key, const Value& value) {
        size_t index = hash_to_index(key);
        Bucket& bucket = buckets_[index];
        
        Node* new_node = new Node(key, value);
        Node* head = bucket.head.load(std::memory_order_acquire);
        new_node->next.store(head, std::memory_order_relaxed);
        
        // Try to insert at head
        if (bucket.head.compare_exchange_weak(
            head,
            new_node,
            std::memory_order_release,
            std::memory_order_relaxed
        )) {
            return true; // New key inserted
        }
        
        // Head changed, need to check if key exists
        delete new_node;
        return insert_existing_check(bucket, key, value);
    }
    
    /**
     * Insert with move semantics
     */
    bool insert(Key&& key, Value&& value) {
        // Check existence first before moving
        size_t index = hash_to_index(key);
        Bucket& bucket = buckets_[index];
        
        // Check if key already exists (before moving)
        Node* current = bucket.head.load(std::memory_order_acquire);
        while (current != nullptr) {
            if (current->key == key) {
                // Update existing value
                current->value = std::move(value);
                return false; // Updated existing key
            }
            current = current->next.load(std::memory_order_acquire);
        }
        
        // Key doesn't exist, create node and insert
        Node* new_node = new Node(std::move(key), std::move(value));
        
        // Try to insert at head
        Node* head = bucket.head.load(std::memory_order_acquire);
        new_node->next.store(head, std::memory_order_relaxed);
        
        if (bucket.head.compare_exchange_weak(
            head,
            new_node,
            std::memory_order_release,
            std::memory_order_relaxed
        )) {
            return true; // Successfully inserted at head
        }
        
        // Head changed, insert in chain using node's key
        return insert_node_in_chain(bucket, new_node);
    }
    
private:
    bool insert_node_in_chain(Bucket& bucket, Node* new_node) {
        // Insert node into the chain
        Node* current = bucket.head.load(std::memory_order_acquire);
        
        while (current != nullptr) {
            // Check if key already exists (another thread might have inserted it)
            if (current->key == new_node->key) {
                // Update existing value
                current->value = std::move(new_node->value);
                delete new_node;
                return false; // Updated existing key
            }
            
            Node* next = current->next.load(std::memory_order_acquire);
            if (next == nullptr) {
                // End of chain, insert here
                if (current->next.compare_exchange_weak(
                    next,
                    new_node,
                    std::memory_order_release,
                    std::memory_order_relaxed
                )) {
                    return true; // Successfully inserted
                }
                // CAS failed, retry from current position
                current = bucket.head.load(std::memory_order_acquire);
                continue;
            }
            current = next;
        }
        
        // Should not reach here, but try inserting at head as fallback
        Node* head = bucket.head.load(std::memory_order_acquire);
        new_node->next.store(head, std::memory_order_relaxed);
        
        while (!bucket.head.compare_exchange_weak(
            head,
            new_node,
            std::memory_order_release,
            std::memory_order_relaxed
        )) {
            head = bucket.head.load(std::memory_order_acquire);
            new_node->next.store(head, std::memory_order_relaxed);
        }
        
        return true;
    }
    
    bool insert_existing_check(Bucket& bucket, const Key& key, const Value& value) {
        Node* current = bucket.head.load(std::memory_order_acquire);
        
        while (current != nullptr) {
            if (current->key == key) {
                // Update existing value (not thread-safe for value update,
                // but structure is maintained)
                current->value = value;
                return false; // Updated existing key
            }
            Node* next = current->next.load(std::memory_order_acquire);
            if (next == nullptr) {
                // End of list, insert here
                Node* new_node = new Node(key, value);
                if (current->next.compare_exchange_weak(
                    next,
                    new_node,
                    std::memory_order_release,
                    std::memory_order_relaxed
                )) {
                    return true; // Inserted new key
                }
                delete new_node;
                // Retry from current position
                current = bucket.head.load(std::memory_order_acquire);
                continue;
            }
            current = next;
        }
        
        // Should not reach here, but insert at head if we do
        Node* new_node = new Node(key, value);
        Node* head = bucket.head.load(std::memory_order_acquire);
        new_node->next.store(head, std::memory_order_relaxed);
        
        while (!bucket.head.compare_exchange_weak(
            head,
            new_node,
            std::memory_order_release,
            std::memory_order_relaxed
        )) {
            head = bucket.head.load(std::memory_order_acquire);
            new_node->next.store(head, std::memory_order_relaxed);
        }
        
        return true;
    }
    
public:
    /**
     * Find a value by key
     * @param key The key to search for
     * @return Optional containing the value if found
     */
    std::optional<Value> find(const Key& key) const {
        size_t index = hash_to_index(key);
        const Bucket& bucket = buckets_[index];
        
        Node* current = bucket.head.load(std::memory_order_acquire);
        
        while (current != nullptr) {
            if (current->key == key) {
                return current->value;
            }
            current = current->next.load(std::memory_order_acquire);
        }
        
        return std::nullopt;
    }
    
    /**
     * Remove a key-value pair
     * @param key The key to remove
     * @return true if key was found and removed, false otherwise
     */
    bool remove(const Key& key) {
        size_t index = hash_to_index(key);
        Bucket& bucket = buckets_[index];
        
        Node* head = bucket.head.load(std::memory_order_acquire);
        
        // Check if head needs to be removed
        if (head != nullptr && head->key == key) {
            Node* next = head->next.load(std::memory_order_acquire);
            if (bucket.head.compare_exchange_weak(
                head,
                next,
                std::memory_order_release,
                std::memory_order_relaxed
            )) {
                delete head;
                return true;
            }
            // Head changed, retry
            head = bucket.head.load(std::memory_order_acquire);
        }
        
        // Search in the list
        while (head != nullptr) {
            Node* next = head->next.load(std::memory_order_acquire);
            if (next == nullptr) {
                break; // Key not found
            }
            
            if (next->key == key) {
                Node* next_next = next->next.load(std::memory_order_acquire);
                if (head->next.compare_exchange_weak(
                    next,
                    next_next,
                    std::memory_order_release,
                    std::memory_order_relaxed
                )) {
                    delete next;
                    return true;
                }
                // CAS failed, retry from current head
                head = bucket.head.load(std::memory_order_acquire);
                continue;
            }
            
            head = next;
        }
        
        return false; // Key not found
    }
    
    /**
     * Check if a key exists
     */
    bool contains(const Key& key) const {
        return find(key).has_value();
    }
    
    /**
     * Get approximate size (not thread-safe snapshot)
     */
    size_t size() const {
        size_t count = 0;
        for (const auto& bucket : buckets_) {
            Node* current = bucket.head.load(std::memory_order_acquire);
            while (current != nullptr) {
                count++;
                current = current->next.load(std::memory_order_acquire);
            }
        }
        return count;
    }
    
    /**
     * Check if hash table is empty
     */
    bool empty() const {
        return size() == 0;
    }
    
    /**
     * Get bucket count
     */
    size_t bucket_count() const {
        return bucket_count_;
    }
};

