#ifndef POLYGLUE_DART_ATTACHMENT_HPP
#define POLYGLUE_DART_ATTACHMENT_HPP

#include <polyglue/abi.h>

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

    polyglue_status invoke(std::uint32_t key, std::uint32_t operation, const std::uint64_t* input, const ByteValues* input_values, std::uint64_t* output, ByteValues* output_values) const noexcept {
        return stored_invoke(key, operation, input, input_values, output, output_values);
    }

   private:
    Invoke stored_invoke;
    Notify stored_notify;
    std::thread::id stored_owner;
    std::atomic<std::uint32_t> pending{0};
};

}  // namespace polyglue::dart

#endif
