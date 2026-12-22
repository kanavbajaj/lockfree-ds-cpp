#pragma once

#include <atomic>
#include <memory>
#include <optional>
#include <vector>
#include <functional>
#include <cassert>
#include <cstdint>
#include <utility>

#include "hazard_pointers.hpp"

/**
 * Lock-free hash table implementation using atomic operations
 * Uses separate chaining with lock-free linked lists
 *
 * Thread-safe: Multiple threads can insert/remove/lookup concurrently
 *
 * Each bucket is a Harris-Michael lock-free linked list:
 * - remove() first marks the node's next pointer (logical delete), then
 *   unlinks it with a CAS (physical delete). The mark stops anyone from
 *   changing the link behind a node that is being removed.
 * - Any search that meets a marked node helps unlink it.
 * - New keys are inserted at the bucket head, only after searching the
 *   chain, and the CAS on the head fails if anything was inserted meanwhile,
 *   so a key is never stored twice.
 * - Values live behind an atomic pointer, so an update swaps in a new value
 *   instead of writing over one that a reader may be copying.
 * - Unlinked nodes and replaced values are retired through hazard pointers
 *   (see hazard_pointers.hpp), so nothing is freed while another thread may
 *   read it, and the CASes cannot be fooled by ABA.
 */
template<typename Key, typename Value, typename Hash = std::hash<Key>>
class LockFreeHashTable {
private:
    struct Node {
        Key key;
        std::atomic<Value*> value;
        std::atomic<Node*> next;  // low bit set = this node is logically deleted

        Node(const Key& k, Value* v)
            : key(k), value(v), next(nullptr) {}
        Node(Key&& k, Value* v)
            : key(std::move(k)), value(v), next(nullptr) {}

        ~Node() {
            delete value.load(std::memory_order_relaxed);
        }
    };

    static bool is_marked(Node* p) {
        return (reinterpret_cast<std::uintptr_t>(p) & 1u) != 0;
    }
    static Node* marked(Node* p) {
        return reinterpret_cast<Node*>(reinterpret_cast<std::uintptr_t>(p) | 1u);
    }
    static Node* unmarked(Node* p) {
        return reinterpret_cast<Node*>(reinterpret_cast<std::uintptr_t>(p) & ~std::uintptr_t(1));
    }

    struct Bucket {
        std::atomic<Node*> head;  // never marked

        Bucket() : head(nullptr) {}

        ~Bucket() {
            // No other thread may use the table while it is destroyed
            Node* current = head.load(std::memory_order_relaxed);
            while (current != nullptr) {
                Node* next = unmarked(current->next.load(std::memory_order_relaxed));
                delete current;
                current = next;
            }
        }
    };

    using HazardRecord = lockfree_detail::HazardPointerDomain::Record;

    // Hazard pointer slots used by this table. search() uses slots 1-3 for
    // the prev, cur and next nodes, rotating which slot plays which role.
    // A pointer is never copied from one slot to another: a scan reading the
    // slots one by one could miss it in the middle of the copy.
    static constexpr std::size_t kHeadSlot = 0;  // insert: head we CAS against; find: the value
    static constexpr std::size_t kSearchSlots[3] = {1, 2, 3};
    
    // mutable: find() is logically read-only but helps unlink removed nodes
    mutable std::vector<Bucket> buckets_;
    Hash hasher_;
    size_t bucket_count_;

    size_t hash_to_index(const Key& key) const {
        return hasher_(key) % bucket_count_;
    }

    /**
     * Search a bucket for key, unlinking any logically deleted nodes on the way.
     * On return, cur and the node owning prev (if any) are protected by
     * hazard pointers, and prev is the link that pointed to cur.
     * Returns true if cur is an unmarked node holding key.
     */
    bool search(Bucket& bucket, const Key& key,
                std::atomic<Node*>*& prev, Node*& cur,
                HazardRecord& hazards) const {
    try_again:
        std::size_t prev_slot = kSearchSlots[0];
        std::size_t cur_slot = kSearchSlots[1];
        std::size_t next_slot = kSearchSlots[2];
        
        prev = &bucket.head;
        cur = hazards.protect(cur_slot, bucket.head);
        
        while (cur != nullptr) {
            Node* next_raw = cur->next.load(std::memory_order_acquire);
            Node* next = unmarked(next_raw);
            hazards.set(next_slot, next);
            
            // Validate: cur is still linked from prev and its next is
            // unchanged, so next was reachable when we published it.
            if (cur->next.load(std::memory_order_seq_cst) != next_raw ||
                prev->load(std::memory_order_seq_cst) != cur) {
                goto try_again;
            }
            
            if (is_marked(next_raw)) {
                // cur is logically deleted: help unlink it
                Node* expected = cur;
                if (!prev->compare_exchange_strong(
                    expected,
                    next,
                    std::memory_order_acq_rel,
                    std::memory_order_relaxed
                )) {
                    goto try_again;
                }
                lockfree_detail::retire(cur);
                // next becomes cur; cur's old slot is free for the next node
                std::swap(cur_slot, next_slot);
                cur = next;
            } else {
                if (cur->key == key) {
                    return true;
                }
                // Step forward: cur becomes the node owning prev, next becomes cur
                std::size_t free_slot = prev_slot;
                prev_slot = cur_slot;
                cur_slot = next_slot;
                next_slot = free_slot;
                prev = &cur->next;
                cur = next;
            }
        }
        return false;
    }
    
    template<typename K>
    bool insert_impl(K&& key, const Value& value) {
        Bucket& bucket = buckets_[hash_to_index(key)];
        HazardRecord& hazards = lockfree_detail::this_thread_hazards();

        Node* new_node = nullptr;  // created the first time we try the head CAS
        const Key* search_key = &key;

        while (true) {
            // Remember the head we will CAS against before searching. If any
            // key is inserted after this point the head changes and the CAS fails.
            Node* head = hazards.protect(kHeadSlot, bucket.head);

            std::atomic<Node*>* prev;
            Node* cur;
            if (search(bucket, *search_key, prev, cur, hazards)) {
                // Key exists: swap in the new value, retire the old one
                Value* old_value = cur->value.exchange(new Value(value), std::memory_order_acq_rel);
                lockfree_detail::retire(old_value);

                if (!is_marked(cur->next.load(std::memory_order_acquire))) {
                    hazards.clear_all();
                    delete new_node; // never published (may be null)
                    return false; // Updated existing key
                }
                // A concurrent remove() deleted the node, so the update would
                // be lost with it. Retry: the key is now absent or re-inserted.
                continue;
            }

            if (new_node == nullptr) {
                new_node = new Node(std::forward<K>(key), new Value(value));
                search_key = &new_node->key;
            }
            new_node->next.store(head, std::memory_order_relaxed);

            if (bucket.head.compare_exchange_strong(
                head,
                new_node,
                std::memory_order_release,
                std::memory_order_relaxed
            )) {
                hazards.clear_all();
                return true; // New key inserted
            }
            // Head changed (insert or remove raced with us): search again
        }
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
        return insert_impl(key, value);
    }

    /**
     * Insert with move semantics (the key is moved into the new node)
     */
    bool insert(Key&& key, Value&& value) {
        // The value is copied for each attempt, because an attempt can lose
        // its copy to a node that a concurrent remove() deletes.
        const Value v(std::move(value));
        return insert_impl(std::move(key), v);
    }

    /**
     * Find a value by key
     * @param key The key to search for
     * @return Optional containing the value if found
     */
    std::optional<Value> find(const Key& key) const {
        Bucket& bucket = buckets_[hash_to_index(key)];
        HazardRecord& hazards = lockfree_detail::this_thread_hazards();

        std::atomic<Node*>* prev;
        Node* cur;
        std::optional<Value> result;
        if (search(bucket, key, prev, cur, hazards)) {
            // Protect the value too: an update may swap it out and retire it
            Value* value = hazards.protect(kHeadSlot, cur->value);
            result = *value;
        }
        hazards.clear_all();
        return result;
    }

    /**
     * Remove a key-value pair
     * @param key The key to remove
     * @return true if key was found and removed, false otherwise
     */
    bool remove(const Key& key) {
        Bucket& bucket = buckets_[hash_to_index(key)];
        HazardRecord& hazards = lockfree_detail::this_thread_hazards();

        while (true) {
            std::atomic<Node*>* prev;
            Node* cur;
            if (!search(bucket, key, prev, cur, hazards)) {
                hazards.clear_all();
                return false; // Key not found
            }

            Node* next = cur->next.load(std::memory_order_acquire);
            if (is_marked(next)) {
                continue; // Another thread is removing it; search again
            }

            // Logical delete: mark cur's next pointer
            if (!cur->next.compare_exchange_strong(
                next,
                marked(next),
                std::memory_order_acq_rel,
                std::memory_order_relaxed
            )) {
                continue;
            }

            // Physical delete: unlink cur. If this fails, a search does it.
            Node* expected = cur;
            if (prev->compare_exchange_strong(
                expected,
                next,
                std::memory_order_acq_rel,
                std::memory_order_relaxed
            )) {
                lockfree_detail::retire(cur);
            } else {
                search(bucket, key, prev, cur, hazards);
            }
            hazards.clear_all();
            return true;
        }
    }

    /**
     * Check if a key exists
     */
    bool contains(const Key& key) const {
        return find(key).has_value();
    }

    /**
     * Get size. Walks the nodes without protecting them, so only call it
     * while no other thread is removing keys.
     */
    size_t size() const {
        size_t count = 0;
        for (const auto& bucket : buckets_) {
            Node* current = bucket.head.load(std::memory_order_acquire);
            while (current != nullptr) {
                Node* next = current->next.load(std::memory_order_acquire);
                if (!is_marked(next)) {
                    count++;
                }
                current = unmarked(next);
            }
        }
        return count;
    }

    /**
     * Check if hash table is empty (same caveat as size())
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
