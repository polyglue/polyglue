#ifndef POLYGLUE_ASYNC_COMPLETION_HPP
#define POLYGLUE_ASYNC_COMPLETION_HPP

#include <polyglue/async.h>

#include <concepts>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace polyglue {

template <typename T>
class Completion {
   public:
    // A submit function reads a copyable value and moves a move-only value, such as a stream source, out of it.
    using Submit = polyglue_status (*)(polyglue_token, T*) noexcept;
    using Fail = polyglue_status (*)(polyglue_token, polyglue_status);

    Completion(polyglue_token completion, polyglue_token execution, Submit submit, Fail fail) noexcept : stored_completion(completion), stored_execution(execution), stored_submit(submit), stored_fail(fail) {}

    Completion(Completion&& other) noexcept : stored_completion(std::exchange(other.stored_completion, {})), stored_execution(std::exchange(other.stored_execution, {})), stored_submit(other.stored_submit), stored_fail(other.stored_fail) {}

    ~Completion() { finish(); }

    [[nodiscard]] bool valid() const noexcept { return stored_execution.ticket != 0; }

    template <typename Value = T>
        requires std::same_as<Value, T> && (!std::is_void_v<T>) && std::copy_constructible<Value>
    polyglue_status complete(const Value& value) const noexcept {
        return valid() ? stored_submit(stored_completion, const_cast<Value*>(&value)) : POLYGLUE_INVALID_STATE;
    }

    template <typename Value = T>
        requires std::same_as<Value, T> && (!std::is_void_v<T>)
    polyglue_status complete(Value&& value) const noexcept {
        return valid() ? stored_submit(stored_completion, &value) : POLYGLUE_INVALID_STATE;
    }

    polyglue_status complete() const noexcept
        requires std::is_void_v<T>
    {
        return valid() ? stored_submit(stored_completion, nullptr) : POLYGLUE_INVALID_STATE;
    }

    polyglue_status fail(polyglue_status status) const noexcept {
        return valid() ? stored_fail(stored_completion, status) : POLYGLUE_INVALID_STATE;
    }

    [[nodiscard]] bool cancelled() const noexcept {
        std::uint8_t cancelled = 0;
        return valid() && polyglue_async_execution_cancelled(stored_execution, &cancelled) == POLYGLUE_OK && cancelled != 0;
    }

   private:
    void finish() noexcept {
        if (valid()) {
            polyglue_async_execution_end(stored_execution);
            polyglue_async_execution_release(stored_execution);
            polyglue_async_completion_release(stored_completion);
        }
    }

    polyglue_token stored_completion;
    polyglue_token stored_execution;
    Submit stored_submit;
    Fail stored_fail;
};

}  // namespace polyglue

#endif
