#ifndef POLYGLUE_DART_ATTACHMENT_HPP
#define POLYGLUE_DART_ATTACHMENT_HPP

#include <polyglue/abi.h>
#include <polyglue/error-details.h>
#include <polyglue/executor.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <polyglue/dart-job.hpp>
#include <thread>

#if defined(_WIN32)
#define POLYGLUE_DART_EXPORT __declspec(dllexport)
#else
#define POLYGLUE_DART_EXPORT __attribute__((visibility("default")))
#endif

namespace polyglue::dart {

using Invoke = polyglue_status(POLYGLUE_CALL*)(std::uint32_t, std::uint32_t, const std::uint64_t*, const detail::ByteValues*, std::uint64_t*, detail::ByteValues*, polyglue_error_details**);
using Materialize = polyglue_status(POLYGLUE_CALL*)(const std::uint64_t*, const detail::ByteValues*);
using Notify = void(POLYGLUE_CALL*)(std::uint32_t);

class Attachment {
   public:
    Attachment(Invoke invoke, Notify notify) noexcept : storedInvoke(invoke), storedNotify(notify), storedOwner(std::this_thread::get_id()) {}

    bool onOwnerThread() const noexcept {
        return std::this_thread::get_id() == storedOwner;
    }

    void addPending() noexcept {
        pending.fetch_add(1, std::memory_order_relaxed);
    }

    void notifyAndRemovePending(std::uint32_t key) noexcept {
        post(key);
        discardPending();
    }

    void discardPending() noexcept {
        pending.fetch_sub(1, std::memory_order_release);
    }

    bool drained() const noexcept {
        return pending.load(std::memory_order_acquire) == 0;
    }

    // The isolate's attachment in the process runtime. Closing it clears the services this isolate set and closes its observations.
    polyglue_token scope() const noexcept {
        return storedScope;
    }

    void adoptScope(polyglue_token scope) noexcept {
        storedScope = scope;
    }

    // Posts a key to the isolate through the listener callable, from any thread. After the isolate ended its listener no longer exists, so nothing is posted.
    void post(std::uint32_t key) noexcept {
        const auto state = storedPosting.fetch_add(1, std::memory_order_acquire);

        if ((state & endedBit) == 0) {
            storedNotify(key);
        }

        storedPosting.fetch_sub(1, std::memory_order_release);
    }

    // Marks the isolate as ended, so no job is queued and nothing is posted to it again, and waits for the posts already running to return.
    void end() noexcept {
        {
            const std::lock_guard lock(storedJobsMutex);
            storedEnded = true;
        }

        storedPosting.fetch_or(endedBit, std::memory_order_acq_rel);

        while ((storedPosting.load(std::memory_order_acquire) & ~endedBit) != 0) {
            std::this_thread::yield();
        }
    }

    static std::uint8_t POLYGLUE_CALL isCurrent(void* cookie) noexcept {
        return static_cast<const Attachment*>(cookie)->onOwnerThread() ? 1 : 0;
    }

    // Native code never queues work onto a Dart isolate through the executor, so every submission is rejected.
    static polyglue_status POLYGLUE_CALL submit(void*, polyglue_task) noexcept {
        return POLYGLUE_SCHEDULER_REJECTED;
    }

    static void POLYGLUE_CALL release(void*) noexcept {}

    polyglue_status invoke(std::uint32_t key, std::uint32_t operation, const std::uint64_t* input, const detail::ByteValues* inputValues, std::uint64_t* output, detail::ByteValues* outputValues, polyglue_error_details** details) const noexcept {
        return storedInvoke(key, operation, input, inputValues, output, outputValues, details);
    }

    // Queues an async operation for a Dart implementation and wakes the isolate, which takes it on its event loop. Key 0 is never a Dart key, so it marks the queue. An ended isolate takes no job.
    bool enqueue(Job* job) noexcept {
        {
            const std::lock_guard lock(storedJobsMutex);

            if (storedEnded) {
                return false;
            }

            if (storedLastJob == nullptr) {
                storedFirstJob = job;
            } else {
                storedLastJob->link(job);
            }

            storedLastJob = job;
        }

        addPending();
        post(0);
        return true;
    }

    Job* takeJob() noexcept {
        const std::lock_guard lock(storedJobsMutex);
        auto* job = storedFirstJob;

        if (job != nullptr) {
            storedFirstJob = job->next();
            job->link(nullptr);

            if (storedFirstJob == nullptr) {
                storedLastJob = nullptr;
            }
        }

        return job;
    }

   private:
    static constexpr std::uint32_t endedBit = 0x80000000U;

    Invoke storedInvoke;
    Notify storedNotify;
    std::thread::id storedOwner;
    polyglue_token storedScope{};
    std::atomic<std::uint32_t> pending{0};
    std::atomic<std::uint32_t> storedPosting{0};
    bool storedEnded = false;
    std::mutex storedJobsMutex;
    Job* storedFirstJob = nullptr;
    Job* storedLastJob = nullptr;
};

}  // namespace polyglue::dart

#endif
