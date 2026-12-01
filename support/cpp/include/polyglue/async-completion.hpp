#ifndef POLYGLUE_ASYNC_COMPLETION_HPP
#define POLYGLUE_ASYNC_COMPLETION_HPP

#include <polyglue/async.h>
#include <polyglue/status-code.hpp>
#include <polyglue/status.hpp>

#include <concepts>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace polyglue {

namespace detail {

class AsyncAbi;

}  // namespace detail

template <typename T>
class Completion {
   public:
    Completion(Completion&& other) noexcept : storedCompletion(std::exchange(other.storedCompletion, {})), storedExecution(std::exchange(other.storedExecution, {})), storedSubmit(other.storedSubmit), storedFail(other.storedFail) {}

    ~Completion() { finish(); }

    [[nodiscard]] bool valid() const noexcept { return storedExecution.ticket != 0; }

    template <typename Value = T>
        requires std::same_as<Value, T> && (!std::is_void_v<T>) && std::copy_constructible<Value>
    Status complete(const Value& value) const noexcept {
        return valid() ? StatusCode::from(storedSubmit(storedCompletion, const_cast<Value*>(&value))) : Status::InvalidState;
    }

    template <typename Value = T>
        requires std::same_as<Value, T> && (!std::is_void_v<T>)
    Status complete(Value&& value) const noexcept {
        return valid() ? StatusCode::from(storedSubmit(storedCompletion, &value)) : Status::InvalidState;
    }

    Status complete() const noexcept
        requires std::is_void_v<T>
    {
        return valid() ? StatusCode::from(storedSubmit(storedCompletion, nullptr)) : Status::InvalidState;
    }

    Status fail(Status status) const noexcept {
        return valid() ? StatusCode::from(storedFail(storedCompletion, StatusCode::code(status))) : Status::InvalidState;
    }

    [[nodiscard]] bool cancelled() const noexcept {
        std::uint8_t cancelled = 0;
        return valid() && StatusCode::from(polyglue_async_execution_cancelled(storedExecution, &cancelled)) == Status::Ok && cancelled != 0;
    }

   private:
    friend class detail::AsyncAbi;

    // A submit function reads a copyable value and moves a move-only value, such as a stream source, out of it.
    using Submit = polyglue_status (*)(polyglue_token, T*) noexcept;
    using Fail = polyglue_status (*)(polyglue_token, polyglue_status);

    Completion(polyglue_token completion, polyglue_token execution, Submit submit, Fail fail) noexcept : storedCompletion(completion), storedExecution(execution), storedSubmit(submit), storedFail(fail) {}

    void finish() noexcept {
        if (valid()) {
            StatusCode::from(polyglue_async_execution_end(storedExecution));
            StatusCode::from(polyglue_async_execution_release(storedExecution));
            StatusCode::from(polyglue_async_completion_release(storedCompletion));
        }
    }

    polyglue_token storedCompletion;
    polyglue_token storedExecution;
    Submit storedSubmit;
    Fail storedFail;
};

}  // namespace polyglue

#endif
