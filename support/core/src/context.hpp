#ifndef POLYGLUE_CONTEXT_HPP
#define POLYGLUE_CONTEXT_HPP

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>

#include "context-counter.hpp"
#include "context-limits.hpp"
#include "correlation-ids.hpp"
#include "resource-budget.hpp"
#include "trace-log.hpp"

namespace polyglue {

class AsyncOperation;

struct Context {
    Context() : trace(false) {}

    Context(ContextLimits configured, bool tracing) : limits(std::move(configured)), trace(tracing) {}

    // Records one transition of this context in its trace log, which does nothing unless the context traces.
    void traced(abi::TraceTransition transition, std::uint64_t attachment = 0, std::uint64_t operation = 0, Status status = Status::Ok) noexcept {
        trace.record(correlation, transition, attachment, operation, status);
    }

    const ContextLimits limits;
    ResourceBudget ownedBytes{limits.limit(ContextBudget::ownedBytes)};
    ResourceBudget temporaryBytes{limits.limit(ContextBudget::temporaryBytes)};
    ResourceBudget accessLeases{limits.limit(ContextBudget::accessLeases)};
    // The bytes that wait in every queue of the context. The limits belong to each attachment and each stream.
    ResourceBudget queuedBytes;
    const std::uint64_t correlation = CorrelationIds::next();
    TraceLog trace;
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

    // A reservation counts one live object only while the counter stays within its limit, so concurrent creations never exceed it and a refused one changes nothing.
    bool reserve(ContextCounter counter) noexcept {
        return reserve(counterFor(counter), limits.limit(counter));
    }

    static bool reserve(std::atomic<std::uint64_t>& live, std::optional<std::uint64_t> limit) noexcept {
        auto current = live.load(std::memory_order_relaxed);

        do {
            if (limit && current >= *limit) {
                return false;
            }
        } while (!live.compare_exchange_weak(current, current + 1, std::memory_order_acq_rel, std::memory_order_relaxed));

        return true;
    }

    std::atomic<std::uint64_t>& counterFor(ContextCounter counter) noexcept {
        switch (counter) {
            case ContextCounter::providers:
                return liveProviders;
            case ContextCounter::operations:
                return liveOperations;
            case ContextCounter::cancellations:
                return liveCancellations;
            case ContextCounter::values:
                return liveValues;
            case ContextCounter::references:
                return liveReferences;
            case ContextCounter::attachments:
                return liveAttachments;
            case ContextCounter::streams:
                return liveStreams;
            case ContextCounter::data:
                return liveData;
        }

        return liveData;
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
    bool await(Predicate drainedNow, std::uint64_t timeoutMilliseconds) {
        std::unique_lock lock(drainMutex);

        // A clock cannot represent every deadline, so a wait longer than a century has none.
        if (timeoutMilliseconds > longestTimedWait) {
            drainChanged.wait(lock, drainedNow);
            return true;
        }

        return drainChanged.wait_for(lock, std::chrono::milliseconds(timeoutMilliseconds), drainedNow);
    }

   private:
    static constexpr std::uint64_t longestTimedWait = std::chrono::milliseconds(std::chrono::hours(24 * 365 * 100)).count();

    std::mutex drainMutex;
    std::condition_variable drainChanged;
};

}  // namespace polyglue

#endif
