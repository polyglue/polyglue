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

    Completion(polyglue_token completion, polyglue_token execution, Submit submit, Fail fail) noexcept : storedCompletion(completion), storedExecution(execution), storedSubmit(submit), storedFail(fail) {}

    Completion(Completion&& other) noexcept : storedCompletion(std::exchange(other.storedCompletion, {})), storedExecution(std::exchange(other.storedExecution, {})), storedSubmit(other.storedSubmit), storedFail(other.storedFail) {}

    ~Completion() { finish(); }

    [[nodiscard]] bool valid() const noexcept { return storedExecution.ticket != 0; }

    template <typename Value = T>
        requires std::same_as<Value, T> && (!std::is_void_v<T>) && std::copy_constructible<Value>
    polyglue_status complete(const Value& value) const noexcept {
        return valid() ? storedSubmit(storedCompletion, const_cast<Value*>(&value)) : POLYGLUE_INVALID_STATE;
    }

    template <typename Value = T>
        requires std::same_as<Value, T> && (!std::is_void_v<T>)
    polyglue_status complete(Value&& value) const noexcept {
        return valid() ? storedSubmit(storedCompletion, &value) : POLYGLUE_INVALID_STATE;
    }

    polyglue_status complete() const noexcept
        requires std::is_void_v<T>
    {
        return valid() ? storedSubmit(storedCompletion, nullptr) : POLYGLUE_INVALID_STATE;
    }

    polyglue_status fail(polyglue_status status) const noexcept {
        return valid() ? storedFail(storedCompletion, status) : POLYGLUE_INVALID_STATE;
    }

    [[nodiscard]] bool cancelled() const noexcept {
        std::uint8_t cancelled = 0;
        return valid() && polyglue_async_execution_cancelled(storedExecution, &cancelled) == POLYGLUE_OK && cancelled != 0;
    }

   private:
    void finish() noexcept {
        if (valid()) {
            polyglue_async_execution_end(storedExecution);
            polyglue_async_execution_release(storedExecution);
            polyglue_async_completion_release(storedCompletion);
        }
    }

    polyglue_token storedCompletion;
    polyglue_token storedExecution;
    Submit storedSubmit;
    Fail storedFail;
};

}  // namespace polyglue

#endif
