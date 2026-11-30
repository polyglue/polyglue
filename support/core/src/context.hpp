#ifndef POLYGLUE_CONTEXT_HPP
#define POLYGLUE_CONTEXT_HPP

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace polyglue {

class AsyncOperation;

struct Context {
    std::atomic<std::uint64_t> live_providers{0};
    std::atomic<std::uint64_t> live_operations{0};
    std::atomic<std::uint64_t> live_cancellations{0};
    std::atomic<std::uint64_t> live_values{0};
    std::atomic<std::uint64_t> live_references{0};
    std::atomic<std::uint64_t> live_attachments{0};
    std::atomic<std::uint64_t> live_streams{0};
    std::atomic<std::uint64_t> live_data{0};
    AsyncOperation* pending_operations = nullptr;
    bool closing = false;

    bool drained() const noexcept {
        return live_providers.load(std::memory_order_acquire) == 0 && live_operations.load(std::memory_order_acquire) == 0 && live_cancellations.load(std::memory_order_acquire) == 0 && live_values.load(std::memory_order_acquire) == 0 && live_references.load(std::memory_order_acquire) == 0 && live_attachments.load(std::memory_order_acquire) == 0 && live_streams.load(std::memory_order_acquire) == 0 && live_data.load(std::memory_order_acquire) == 0;
    }

    // Every drain counter is decremented under the drain mutex, so a waiter never misses the last release.
    void retire(std::atomic<std::uint64_t>& counter) noexcept {
        {
            const std::lock_guard lock(drain_mutex_);
            counter.fetch_sub(1, std::memory_order_release);
        }

        drain_changed_.notify_all();
    }

    template <typename Predicate>
    bool await(Predicate drained_now, std::chrono::milliseconds timeout) {
        std::unique_lock lock(drain_mutex_);
        return drain_changed_.wait_for(lock, timeout, drained_now);
    }

   private:
    std::mutex drain_mutex_;
    std::condition_variable drain_changed_;
};

}  // namespace polyglue

#endif
