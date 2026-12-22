#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <vector>

/**
 * Hazard pointers: safe memory reclamation for the lock-free structures.
 *
 * The problem they solve: in a lock-free structure a thread can read a
 * pointer to a node, get preempted, and then dereference it after another
 * thread has unlinked and deleted that node (use-after-free). Deleting the
 * node also lets the allocator hand the same address to a new node, which is
 * what makes the ABA problem possible.
 *
 * The idea (Maged Michael, 2004):
 *   1. Before a thread dereferences a shared node, it publishes the node's
 *      address in one of its "hazard pointer" slots, then re-reads the shared
 *      pointer to check the node is still reachable.
 *   2. A thread that unlinks a node does not delete it. It "retires" it into
 *      its own retire list.
 *   3. When the retire list gets long, the thread scans every thread's hazard
 *      slots and deletes only the retired nodes nobody has published.
 *
 * So a node is never freed while any thread may still read it, and while a
 * thread protects a node its address cannot be reused, so a CAS that expects
 * that address cannot be fooled by ABA.
 *
 * One process-wide domain is shared by all the structures. Each thread gets a
 * record with kSlotsPerThread slots the first time it uses a structure, and
 * hands the record back when it exits.
 */
namespace lockfree_detail {

class HazardPointerDomain {
public:
    static constexpr std::size_t kSlotsPerThread = 4;

    struct Record {
        std::atomic<void*> hazard[kSlotsPerThread];
        std::atomic<bool> active{true};
        Record* next = nullptr;  // never changes once the record is published

        struct Retired {
            void* ptr;
            void (*deleter)(void*);
        };
        std::vector<Retired> retired;  // only touched by the owning thread

        Record() {
            for (auto& h : hazard) h.store(nullptr, std::memory_order_relaxed);
        }

        /**
         * Publish src's current value in slot i and return it. On return the
         * pointed-to object cannot be freed until the slot is cleared or
         * reused, as long as objects are retired only after being unlinked
         * from src.
         */
        template<typename T>
        T* protect(std::size_t i, const std::atomic<T*>& src) {
            T* p = src.load(std::memory_order_relaxed);
            while (true) {
                hazard[i].store(p, std::memory_order_seq_cst);
                T* again = src.load(std::memory_order_seq_cst);
                if (again == p) return p;
                p = again;
            }
        }

        /** Publish p in slot i without validating (caller validates). */
        void set(std::size_t i, void* p) {
            hazard[i].store(p, std::memory_order_seq_cst);
        }

        void clear(std::size_t i) {
            hazard[i].store(nullptr, std::memory_order_release);
        }

        void clear_all() {
            for (auto& h : hazard) h.store(nullptr, std::memory_order_release);
        }
    };

    HazardPointerDomain() = default;
    HazardPointerDomain(const HazardPointerDomain&) = delete;
    HazardPointerDomain& operator=(const HazardPointerDomain&) = delete;

    /** Runs at program exit, when no other thread uses the structures. */
    ~HazardPointerDomain() {
        Record* r = head_.load(std::memory_order_acquire);
        while (r != nullptr) {
            for (auto& item : r->retired) item.deleter(item.ptr);
            Record* next = r->next;
            delete r;
            r = next;
        }
    }

    /** Take an unused record, or add a new one to the list. */
    Record* acquire() {
        for (Record* r = head_.load(std::memory_order_acquire); r != nullptr; r = r->next) {
            bool expected = false;
            if (!r->active.load(std::memory_order_relaxed) &&
                r->active.compare_exchange_strong(expected, true,
                                                  std::memory_order_acquire,
                                                  std::memory_order_relaxed)) {
                return r;
            }
        }

        Record* r = new Record();
        Record* old_head = head_.load(std::memory_order_relaxed);
        do {
            r->next = old_head;
        } while (!head_.compare_exchange_weak(old_head, r,
                                              std::memory_order_release,
                                              std::memory_order_relaxed));
        record_count_.fetch_add(1, std::memory_order_relaxed);
        return r;
    }

    /** Called when a thread exits. Leftover retired nodes stay with the record. */
    void release(Record* r) {
        r->clear_all();
        scan(r);
        r->active.store(false, std::memory_order_release);
    }

    /** Hand a node that is already unlinked to the domain for deletion. */
    void retire(Record* r, void* ptr, void (*deleter)(void*)) {
        r->retired.push_back({ptr, deleter});
        // Scan once the list is clearly longer than the number of slots that
        // could protect nodes, so each scan frees a good share of the list.
        std::size_t threshold =
            2 * kSlotsPerThread * record_count_.load(std::memory_order_relaxed) + 16;
        if (r->retired.size() >= threshold) {
            scan(r);
        }
    }

    /** Delete every node in r's retire list that no thread has published. */
    void scan(Record* r) {
        // Pairs with the seq_cst store and re-read in protect(): either the
        // reader saw the node unlinked and gave up, or we see its hazard.
        std::atomic_thread_fence(std::memory_order_seq_cst);

        std::vector<void*> protected_ptrs;
        for (Record* rec = head_.load(std::memory_order_acquire); rec != nullptr; rec = rec->next) {
            for (auto& h : rec->hazard) {
                void* p = h.load(std::memory_order_seq_cst);
                if (p != nullptr) protected_ptrs.push_back(p);
            }
        }
        std::sort(protected_ptrs.begin(), protected_ptrs.end());

        std::vector<Record::Retired> still_protected;
        for (auto& item : r->retired) {
            if (std::binary_search(protected_ptrs.begin(), protected_ptrs.end(), item.ptr)) {
                still_protected.push_back(item);
            } else {
                item.deleter(item.ptr);
            }
        }
        r->retired.swap(still_protected);
    }

private:
    std::atomic<Record*> head_{nullptr};
    std::atomic<std::size_t> record_count_{0};
};

inline HazardPointerDomain& hazard_domain() {
    static HazardPointerDomain domain;
    return domain;
}

/** Owns the calling thread's record for the lifetime of the thread. */
class ThreadHazards {
public:
    ThreadHazards() : record_(hazard_domain().acquire()) {}
    ~ThreadHazards() { hazard_domain().release(record_); }
    ThreadHazards(const ThreadHazards&) = delete;
    ThreadHazards& operator=(const ThreadHazards&) = delete;

    HazardPointerDomain::Record& record() { return *record_; }

private:
    HazardPointerDomain::Record* record_;
};

/** The calling thread's hazard pointer slots. */
inline HazardPointerDomain::Record& this_thread_hazards() {
    static thread_local ThreadHazards hazards;
    return hazards.record();
}

/** Retire a node of type T; it is deleted once no thread protects it. */
template<typename T>
void retire(T* ptr) {
    hazard_domain().retire(&this_thread_hazards(), ptr,
                           [](void* p) { delete static_cast<T*>(p); });
}

}  // namespace lockfree_detail
