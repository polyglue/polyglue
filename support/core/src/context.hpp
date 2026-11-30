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
    std::atomic<std::uint64_t> liveProviders{0};
    std::atomic<std::uint64_t> liveOperations{0};
    std::atomic<std::uint64_t> liveCancellations{0};
    std::atomic<std::uint64_t> liveValues{0};
    std::atomic<std::uint64_t> liveReferences{0};
    std::atomic<std::uint64_t> liveAttachments{0};
    std::atomic<std::uint64_t> liveStreams{0};
    std::atomic<std::uint64_t> liveData{0};
    AsyncOperation* pendingOperations = nullptr;
    bool closing = false;

    bool drained() const noexcept {
        return liveProviders.load(std::memory_order_acquire) == 0 && liveOperations.load(std::memory_order_acquire) == 0 && liveCancellations.load(std::memory_order_acquire) == 0 && liveValues.load(std::memory_order_acquire) == 0 && liveReferences.load(std::memory_order_acquire) == 0 && liveAttachments.load(std::memory_order_acquire) == 0 && liveStreams.load(std::memory_order_acquire) == 0 && liveData.load(std::memory_order_acquire) == 0;
    }

    // Every drain counter is decremented under the drain mutex, so a waiter never misses the last release.
    void retire(std::atomic<std::uint64_t>& counter) noexcept {
        {
            const std::lock_guard lock(drainMutex);
            counter.fetch_sub(1, std::memory_order_release);
        }

        drainChanged.notify_all();
    }

    template <typename Predicate>
    bool await(Predicate drainedNow, std::chrono::milliseconds timeout) {
        std::unique_lock lock(drainMutex);
        return drainChanged.wait_for(lock, timeout, drainedNow);
    }

   private:
    std::mutex drainMutex;
    std::condition_variable drainChanged;
};

}  // namespace polyglue

#endif
