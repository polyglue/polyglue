#ifndef POLYGLUE_DART_ATTACHMENT_HPP
#define POLYGLUE_DART_ATTACHMENT_HPP

#include <polyglue/abi.h>
#include <polyglue/error-details.h>
#include <polyglue/executor.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <polyglue/dart-job.hpp>
#include <polyglue/dart-vm.hpp>
#include <thread>
#include <unordered_map>

#if defined(_WIN32)
#define POLYGLUE_DART_EXPORT __declspec(dllexport)
#else
#define POLYGLUE_DART_EXPORT __attribute__((visibility("default")))
#endif

namespace polyglue::dart {

using Invoke = Status(POLYGLUE_CALL*)(std::uint32_t, std::uint32_t, const std::uint64_t*, const detail::ByteValues*, std::uint64_t*, detail::ByteValues*, abi::ErrorDetails**);
using Materialize = Status(POLYGLUE_CALL*)(const std::uint64_t*, const detail::ByteValues*);
using Notify = void(POLYGLUE_CALL*)(std::uint32_t);

class Attachment {
   public:
    // The isolate that attaches is the one the calling thread runs.
    Attachment(const Vm& vm, Invoke invoke, Notify notify) noexcept : storedInvoke(invoke), storedNotify(notify), storedVm(vm), storedIsolate(vm.currentIsolate()), storedPort(vm.mainPort()) {}

    // Whether the calling thread runs the isolate or is the one thread the isolate is pinned to. The VM may resume an isolate on any thread of its pool, so only the VM can tell. After the isolate ended no thread runs it.
    bool onIsolate() const noexcept {
        if ((storedPosting.load(std::memory_order_acquire) & endedBit) != 0) {
            return false;
        }

        return storedVm.currentIsolate() == storedIsolate || storedVm.ownsIsolate(storedPort);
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

    // Waits until the native threads that released the last objects of the isolate have left their callbacks. The isolate learns of a release a moment before such a thread is done with it.
    bool awaitDrained(std::chrono::milliseconds limit) const noexcept {
        const auto deadline = std::chrono::steady_clock::now() + limit;

        while (pending.load(std::memory_order_acquire) != 0) {
            if (std::chrono::steady_clock::now() >= deadline) {
                return false;
            }

            std::this_thread::yield();
        }

        return true;
    }

    // The isolate's attachment in the process runtime. Closing it clears the services this isolate set and closes its observations.
    abi::Token scope() const noexcept {
        return storedScope;
    }

    void adoptScope(abi::Token scope) noexcept {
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
        return static_cast<const Attachment*>(cookie)->onIsolate() ? 1 : 0;
    }

    // Native code never queues work onto a Dart isolate through the executor, so every submission is rejected.
    static abi::Status POLYGLUE_CALL submit(void*, abi::Task) noexcept {
        return Status::SchedulerRejected;
    }

    static void POLYGLUE_CALL release(void*) noexcept {}

    Status invoke(std::uint32_t key, std::uint32_t operation, const std::uint64_t* input, const detail::ByteValues* inputValues, std::uint64_t* output, detail::ByteValues* outputValues, abi::ErrorDetails** details) const noexcept {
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

    void addProvider(const void* provider, std::uint32_t key) {
        const std::lock_guard lock(storedProvidersMutex);
        storedProviders.emplace(provider, key);
    }

    void removeProvider(const void* provider) noexcept {
        const std::lock_guard lock(storedProvidersMutex);
        storedProviders.erase(provider);
    }

    // The key of the Dart implementation a provider cookie belongs to, or 0 when the cookie is not one of this isolate's providers.
    std::uint32_t keyOf(const void* cookie) const noexcept {
        const std::lock_guard lock(storedProvidersMutex);
        const auto found = storedProviders.find(cookie);
        return found == storedProviders.end() ? 0 : found->second;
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
    const Vm storedVm;
    const Vm::Isolate storedIsolate;
    const Vm::Port storedPort;
    abi::Token storedScope{};
    std::atomic<std::uint32_t> pending{0};
    std::atomic<std::uint32_t> storedPosting{0};
    bool storedEnded = false;
    std::mutex storedJobsMutex;
    Job* storedFirstJob = nullptr;
    Job* storedLastJob = nullptr;
    mutable std::mutex storedProvidersMutex;
    std::unordered_map<const void*, std::uint32_t> storedProviders;
};

}  // namespace polyglue::dart

#endif
