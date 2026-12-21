#ifndef VAULT_FAULT_INJECTOR_HPP
#define VAULT_FAULT_INJECTOR_HPP

#include <atomic>
#include <cstddef>
#include <cstdlib>

namespace vault::sample {

// Counts every C++ allocation of the process and fails the one an armed sweep selects on the calling thread, so each allocation point of a call is reached in turn. A benchmark reads the total to report the allocations of each operation.
class FaultInjector {
   public:
    static inline std::atomic<long> live{0};
    static inline std::atomic<long> total{0};
    static inline thread_local long remaining = -1;
    static inline thread_local bool fired = false;

    static void arm(long point) noexcept {
        fired = false;
        remaining = point;
    }

    static bool disarm() noexcept {
        remaining = -1;
        return fired;
    }

    static void* allocate(std::size_t size) noexcept {
        if (remaining == 0) {
            remaining = -1;
            fired = true;
            return nullptr;
        }

        if (remaining > 0) {
            --remaining;
        }

        auto* memory = std::malloc(size == 0 ? 1 : size);

        if (memory != nullptr) {
            live.fetch_add(1, std::memory_order_relaxed);
            total.fetch_add(1, std::memory_order_relaxed);
        }

        return memory;
    }

    static void release(void* memory) noexcept {
        if (memory == nullptr) {
            return;
        }

        live.fetch_sub(1, std::memory_order_relaxed);
        std::free(memory);
    }
};

}  // namespace vault::sample

#endif
