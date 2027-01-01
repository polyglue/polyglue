#ifndef POLYGLUE_TRACE_LOG_HPP
#define POLYGLUE_TRACE_LOG_HPP

#include <polyglue/abi.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>

namespace polyglue {

// The bounded trace of one context, off unless the context opens with tracing. A transition records itself only when the log is free and has room, so recording never blocks a release path, and every event the log cannot keep counts as dropped. A reader moves the events out under the log's own lock, outside every runtime lock.
class TraceLog {
   public:
    static constexpr std::size_t capacity = 1024;

    // The buffer exists only for a traced context, and its allocation failure fails the context open.
    explicit TraceLog(bool tracing) : events(tracing ? std::make_unique<std::array<abi::TraceEvent, capacity>>() : nullptr) {}

    void record(std::uint64_t context, abi::TraceTransition transition, std::uint64_t attachment, std::uint64_t operation, Status status) noexcept {
        if (!events) {
            return;
        }

        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - opened).count();
        std::unique_lock lock(mutex, std::try_to_lock);

        if (!lock.owns_lock() || size == capacity) {
            dropped.fetch_add(1, std::memory_order_relaxed);
            return;
        }

        (*events)[(first + size) % capacity] = {context, attachment, operation, static_cast<std::uint64_t>(elapsed), transition, status};
        ++size;
    }

    void read(abi::TraceEvent* output, std::uint32_t outputCapacity, std::uint32_t& count, std::uint64_t& droppedEvents) noexcept {
        count = 0;
        droppedEvents = 0;

        if (!events) {
            return;
        }

        const std::lock_guard lock(mutex);
        const auto moved = std::min<std::size_t>(size, outputCapacity);

        for (std::size_t index = 0; index < moved; ++index) {
            output[index] = (*events)[(first + index) % capacity];
        }

        first = (first + moved) % capacity;
        size -= moved;
        count = static_cast<std::uint32_t>(moved);
        droppedEvents = dropped.exchange(0, std::memory_order_relaxed);
    }

   private:
    const std::chrono::steady_clock::time_point opened = std::chrono::steady_clock::now();
    std::mutex mutex;
    const std::unique_ptr<std::array<abi::TraceEvent, capacity>> events;
    std::size_t first = 0;
    std::size_t size = 0;
    std::atomic<std::uint64_t> dropped{0};
};

}  // namespace polyglue

#endif
