#ifndef POLYGLUE_DART_ATTACHMENT_HPP
#define POLYGLUE_DART_ATTACHMENT_HPP

#include <polyglue/abi.h>
#include <polyglue/error-details.h>
#include <polyglue/executor.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <polyglue/dart-job-list.hpp>
#include <polyglue/dart-job.hpp>
#include <polyglue/dart-vm.hpp>
#include <polyglue/dart-waiter.hpp>
#include <thread>
#include <unordered_map>
#include <utility>

#if defined(_WIN32)
#define POLYGLUE_DART_EXPORT __declspec(dllexport)
#else
#define POLYGLUE_DART_EXPORT __attribute__((visibility("default")))
#endif

namespace polyglue::dart {

using Invoke = Status(POLYGLUE_CALL*)(std::uint32_t, std::uint32_t, const std::uint64_t*, const detail::ByteValues*, std::uint64_t*, detail::ByteValues*, abi::ErrorDetails**);
using Materialize = Status(POLYGLUE_CALL*)(const std::uint64_t*, const detail::ByteValues*);
using Notify = void(POLYGLUE_CALL*)(std::uint32_t);

class StreamProducer;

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

    const Vm& vm() const noexcept {
        return storedVm;
    }

    Vm::Isolate isolate() const noexcept {
        return storedIsolate;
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

            storedQueued.add(job);

            // A thread that waits for another isolate inside a call of this one runs the job there, because its event loop cannot.
            if (storedResting != nullptr && job->waiter() != nullptr) {
                storedResting->wake();
            }
        }

        addPending();
        post(0);
        return true;
    }

    // Runs the calls that other threads queue to this isolate while its own thread waits for the result of a call to another isolate. Without it, a callback into this isolate would wait for the thread that waits for it. Async operations stay queued for the event loop.
    Status serveUntil(Waiter& waiter) noexcept {
        auto* outer = rest(&waiter);

        do {
            while (auto* job = takeWaitingJob()) {
                const auto status = storedInvoke(job->key(), job->operation(), job->inputView(), job->inputValuesView(), job->output(), job->outputValues(), job->details());
                retire(job);
                discardPending();
                job->waiter()->signal(status);
            }
        } while (!waiter.rest());

        (void)rest(outer);
        return waiter.wait();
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

    // Moves the first queued call to the running ones and returns it, or null when the queue is empty.
    Job* takeJob() noexcept {
        const std::lock_guard lock(storedJobsMutex);
        return run(storedQueued.first());
    }

    // Forgets a running call that is about to finish.
    void retire(Job* job) noexcept {
        const std::lock_guard lock(storedJobsMutex);
        storedRunning.remove(job);
    }

    // The first call the isolate took and never finished, which only an ended isolate leaves behind.
    Job* unfinished() const noexcept {
        const std::lock_guard lock(storedJobsMutex);
        return storedRunning.first();
    }

    // The attachment keeps the streams its implementations produce until each one ends, so an ended isolate can end them for their readers.
    void addStream(std::shared_ptr<StreamProducer> producer) {
        const std::lock_guard lock(storedStreamsMutex);
        const auto* key = producer.get();
        storedStreams.emplace(key, std::move(producer));
    }

    std::shared_ptr<StreamProducer> removeStream(const StreamProducer* producer) noexcept {
        const std::lock_guard lock(storedStreamsMutex);
        auto node = storedStreams.extract(producer);
        return node.empty() ? nullptr : std::move(node.mapped());
    }

    // Any stream that has not ended, or null.
    std::shared_ptr<StreamProducer> openStream() const noexcept {
        const std::lock_guard lock(storedStreamsMutex);
        return storedStreams.empty() ? nullptr : storedStreams.begin()->second;
    }

   private:
    Waiter* rest(Waiter* waiter) noexcept {
        const std::lock_guard lock(storedJobsMutex);
        return std::exchange(storedResting, waiter);
    }

    // The first queued call whose caller waits, wherever it is in the queue.
    Job* takeWaitingJob() noexcept {
        const std::lock_guard lock(storedJobsMutex);
        auto* job = storedQueued.first();

        while (job != nullptr && job->waiter() == nullptr) {
            job = job->next();
        }

        return run(job);
    }

    // The jobs mutex is held.
    Job* run(Job* job) noexcept {
        if (job != nullptr) {
            storedQueued.remove(job);
            storedRunning.add(job);
        }

        return job;
    }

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
    mutable std::mutex storedJobsMutex;
    JobList storedQueued;
    JobList storedRunning;
    Waiter* storedResting = nullptr;
    mutable std::mutex storedProvidersMutex;
    std::unordered_map<const void*, std::uint32_t> storedProviders;
    mutable std::mutex storedStreamsMutex;
    std::unordered_map<const StreamProducer*, std::shared_ptr<StreamProducer>> storedStreams;
};

}  // namespace polyglue::dart

#endif
