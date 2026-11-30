#ifndef POLYGLUE_CONTEXT_HPP
#define POLYGLUE_CONTEXT_HPP

#include <atomic>
#include <cstdint>

namespace polyglue {

class AsyncOperation;

struct Context {
    std::atomic<std::uint64_t> live_providers{0};
    std::atomic<std::uint64_t> live_operations{0};
    std::atomic<std::uint64_t> live_cancellations{0};
    std::atomic<std::uint64_t> live_values{0};
    std::atomic<std::uint64_t> live_references{0};
    AsyncOperation* pending_operations = nullptr;
    bool closing = false;

    bool drained() const noexcept {
        return live_providers.load(std::memory_order_acquire) == 0 && live_operations.load(std::memory_order_acquire) == 0 && live_cancellations.load(std::memory_order_acquire) == 0 && live_values.load(std::memory_order_acquire) == 0 && live_references.load(std::memory_order_acquire) == 0;
    }
};

}  // namespace polyglue

#endif
