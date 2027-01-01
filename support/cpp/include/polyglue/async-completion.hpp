#ifndef POLYGLUE_ASYNC_COMPLETION_HPP
#define POLYGLUE_ASYNC_COMPLETION_HPP

#include <polyglue/bridge.h>

#include <concepts>
#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <new>
#include <polyglue/async-start.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <polyglue/type-contract.hpp>
#include <polyglue/value-size.hpp>
#include <string_view>
#include <type_traits>
#include <utility>

namespace polyglue {

namespace detail {

class AsyncAbi;

}  // namespace detail

// The right to finish an async call. An implementation completes or fails it once, at once or later and from any thread.
template <typename T>
class Completion {
   public:
    Completion(Completion&& other) noexcept : storedCompletion(std::exchange(other.storedCompletion, {})) {}
    Completion& operator=(Completion&&) = delete;
    ~Completion() { finish(); }

    [[nodiscard]] bool valid() const noexcept { return storedCompletion.execution.ticket != 0; }

    template <typename Value = T>
        requires(!std::is_void_v<T> && std::constructible_from<T, Value>)
    Status complete(Value&& value) const noexcept {
        if (!valid()) {
            return Status::InvalidState;
        }

        try {
            auto owned = std::make_unique<T>(std::forward<Value>(value));
            abi::Payload payload{owned.get(), Completion::destroy, detail::ValueSize::of(*owned)};
            const auto status = settle(Status::Ok, payload);

            if (payload.data == nullptr) {
                (void)owned.release();
            }

            return status;
        } catch (const std::bad_alloc&) {
            (void)fail(Status::ResourceExhausted);
            return Status::ResourceExhausted;
        } catch (const std::exception& error) {
            (void)fail(Status::ProviderFailed, error.what());
            return Status::ProviderFailed;
        }
    }

    Status complete() const noexcept
        requires std::is_void_v<T>
    {
        abi::Payload payload{};
        return valid() ? settle(Status::Ok, payload) : Status::InvalidState;
    }

    // Fails the call with a safe message that its caller receives in the error details. An empty message stands for the status name.
    Status fail(Status status, std::string_view message = {}) const noexcept {
        if (!valid()) {
            return Status::InvalidState;
        }

        const char* name = polyglue_status_name(status);
        const std::string_view text = message.empty() && name != nullptr ? std::string_view(name) : message;
        return static_cast<Status>(polyglue_async_fail(storedCompletion, status, {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()}, nullptr));
    }

    [[nodiscard]] bool cancelled() const noexcept {
        std::uint8_t cancelled = 0;
        return valid() && polyglue_async_cancelled(storedCompletion, &cancelled, nullptr) == Status::Ok && cancelled != 0;
    }

    // Calls stop once when the caller cancels or the runtime closes, on the thread that does it. When that already happened, stop runs at once on this thread, before onCancel returns.
    // No runtime lock is held, so stop may cancel another future, complete this operation and destroy this completion. It must not throw or block.
    // Destroying the completion drops a stop that did not start. One that started on another thread at that moment still finishes, so it owns what it captures.
    // One stop waits at a time, and another returns InvalidState.
    Status onCancel(std::function<void()> stop) const {
        if (!stop) {
            return Status::InvalidArgument;
        }

        if (!valid()) {
            return Status::InvalidState;
        }

        auto owned = std::make_unique<std::function<void()>>(std::move(stop));
        abi::Notification notification{owned.get(), Completion::notify, Completion::forget};
        const auto status = static_cast<Status>(polyglue_async_on_cancel(storedCompletion, &notification, nullptr));

        if (status == Status::Ok) {
            (void)owned.release();
        }

        return status;
    }

   private:
    friend class detail::AsyncAbi;

    explicit Completion(abi::Completion completion) noexcept : storedCompletion(completion) {}

    static void POLYGLUE_CALL notify(void* data) noexcept { (*static_cast<std::function<void()>*>(data))(); }
    static void POLYGLUE_CALL forget(void* data) noexcept { const std::unique_ptr<std::function<void()>> owned(static_cast<std::function<void()>*>(data)); }

    static void POLYGLUE_CALL destroy(void* value) noexcept {
        if constexpr (!std::is_void_v<T>) {
            const std::unique_ptr<T> owned(static_cast<T*>(value));
        }
    }

    Status settle(Status status, abi::Payload& payload) const noexcept { return static_cast<Status>(polyglue_async_settle(storedCompletion.completion, detail::TypeContract<T>::value, status, &payload, nullptr)); }

    void finish() noexcept {
        if (valid() && !detail::AsyncStart::abandon(storedCompletion.execution)) {
            (void)polyglue_async_end(storedCompletion, nullptr);
        }
    }

    abi::Completion storedCompletion;
};

}  // namespace polyglue

#endif
