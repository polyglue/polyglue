#ifndef POLYGLUE_DART_ATTACHMENT_HPP
#define POLYGLUE_DART_ATTACHMENT_HPP

#include <polyglue/abi.h>
#include <polyglue/executor.h>

#include <atomic>
#include <cstdint>
#include <thread>

#if defined(_WIN32)
#define POLYGLUE_DART_EXPORT __declspec(dllexport)
#else
#define POLYGLUE_DART_EXPORT __attribute__((visibility("default")))
#endif

namespace polyglue {
class ByteValues;
}

namespace polyglue::dart {

using Invoke = polyglue_status(POLYGLUE_CALL*)(std::uint32_t, std::uint32_t, const std::uint64_t*, const ByteValues*, std::uint64_t*, ByteValues*);
using Materialize = polyglue_status(POLYGLUE_CALL*)(const std::uint64_t*, const ByteValues*);
using Notify = void(POLYGLUE_CALL*)(std::uint32_t);

class Attachment {
   public:
    Attachment(Invoke invoke, Notify notify) noexcept : stored_invoke(invoke), stored_notify(notify), stored_owner(std::this_thread::get_id()) {}

    bool on_owner_thread() const noexcept {
        return std::this_thread::get_id() == stored_owner;
    }

    void add_pending() noexcept {
        pending.fetch_add(1, std::memory_order_relaxed);
    }

    void notify_and_remove_pending(std::uint32_t key) noexcept {
        stored_notify(key);
        discard_pending();
    }

    void discard_pending() noexcept {
        pending.fetch_sub(1, std::memory_order_release);
    }

    bool drained() const noexcept {
        return pending.load(std::memory_order_acquire) == 0;
    }

    // The isolate's attachment in the process runtime. Closing it clears the services this isolate set and closes its observations.
    polyglue_token scope() const noexcept {
        return stored_scope;
    }

    void adopt_scope(polyglue_token scope) noexcept {
        stored_scope = scope;
    }

    // Posts a key to the isolate through the listener callable, from any thread.
    void post(std::uint32_t key) const noexcept {
        stored_notify(key);
    }

    static std::uint8_t POLYGLUE_CALL is_current(void* cookie) noexcept {
        return static_cast<const Attachment*>(cookie)->on_owner_thread() ? 1 : 0;
    }

    // Native code never queues work onto a Dart isolate through the executor, so every submission is rejected.
    static polyglue_status POLYGLUE_CALL submit(void*, polyglue_task) noexcept {
        return POLYGLUE_SCHEDULER_REJECTED;
    }

    static void POLYGLUE_CALL release(void*) noexcept {}

    polyglue_status invoke(std::uint32_t key, std::uint32_t operation, const std::uint64_t* input, const ByteValues* input_values, std::uint64_t* output, ByteValues* output_values) const noexcept {
        return stored_invoke(key, operation, input, input_values, output, output_values);
    }

   private:
    Invoke stored_invoke;
    Notify stored_notify;
    std::thread::id stored_owner;
    polyglue_token stored_scope{};
    std::atomic<std::uint32_t> pending{0};
};

}  // namespace polyglue::dart

#endif
