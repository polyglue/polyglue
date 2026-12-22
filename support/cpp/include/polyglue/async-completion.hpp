#ifndef POLYGLUE_ASYNC_COMPLETION_HPP
#define POLYGLUE_ASYNC_COMPLETION_HPP

#include <polyglue/async.h>

#include <concepts>
#include <cstdint>
#include <polyglue/error-details-abi.hpp>
#include <polyglue/status.hpp>
#include <string_view>
#include <type_traits>
#include <utility>

namespace polyglue {

namespace detail {

class AsyncAbi;

}  // namespace detail

template <typename T>
class Completion {
   public:
    Completion(Completion&& other) noexcept : storedCompletion(std::exchange(other.storedCompletion, {})), storedExecution(std::exchange(other.storedExecution, {})), storedSubmit(other.storedSubmit), storedFail(other.storedFail), storedFailDetails(other.storedFailDetails), storedOperation(other.storedOperation) {}

    ~Completion() { finish(); }

    [[nodiscard]] bool valid() const noexcept { return storedExecution.ticket != 0; }

    template <typename Value = T>
        requires std::same_as<Value, T> && (!std::is_void_v<T>) && std::copy_constructible<Value>
    Status complete(const Value& value) const noexcept {
        return valid() ? static_cast<Status>(storedSubmit(storedCompletion, const_cast<Value*>(&value))) : Status::InvalidState;
    }

    template <typename Value = T>
        requires std::same_as<Value, T> && (!std::is_void_v<T>)
    Status complete(Value&& value) const noexcept {
        return valid() ? static_cast<Status>(storedSubmit(storedCompletion, &value)) : Status::InvalidState;
    }

    Status complete() const noexcept
        requires std::is_void_v<T>
    {
        return valid() ? static_cast<Status>(storedSubmit(storedCompletion, nullptr)) : Status::InvalidState;
    }

    Status fail(Status status) const noexcept {
        return fail(status, {});
    }

    // Fails the operation with a safe message the caller receives in its error details. An empty message stands for the status name.
    Status fail(Status status, std::string_view message) const noexcept {
        if (!valid()) {
            return Status::InvalidState;
        }

        const auto code = status;
        const char* name = polyglue_status_name(code);
        const std::string_view text = message.empty() && name != nullptr ? std::string_view(name) : message;
        abi::ErrorDetails* details = nullptr;
        detail::ErrorDetailsAbi::publish(&details, code, storedOperation, "provider", text);

        if (details == nullptr) {
            return static_cast<Status>(storedFail(storedCompletion, code));
        }

        return static_cast<Status>(storedFailDetails(storedCompletion, details));
    }

    [[nodiscard]] bool cancelled() const noexcept {
        std::uint8_t cancelled = 0;
        return valid() && polyglue_async_execution_cancelled(storedExecution, &cancelled, nullptr) == Status::Ok && cancelled != 0;
    }

   private:
    friend class detail::AsyncAbi;

    // A submit function reads a copyable value and moves a move-only value, such as a stream source, out of it.
    using Submit = abi::Status (*)(abi::Token, T*) noexcept;
    using Fail = abi::Status (*)(abi::Token, abi::Status);
    using FailDetails = abi::Status (*)(abi::Token, abi::ErrorDetails*);

    Completion(abi::Token completion, abi::Token execution, Submit submit, Fail fail, FailDetails failDetails, std::string_view operation) noexcept : storedCompletion(completion), storedExecution(execution), storedSubmit(submit), storedFail(fail), storedFailDetails(failDetails), storedOperation(operation) {}

    void finish() noexcept {
        if (valid()) {
            polyglue_async_execution_end(storedExecution, nullptr);
            polyglue_async_execution_release(storedExecution, nullptr);
            polyglue_async_completion_release(storedCompletion, nullptr);
        }
    }

    abi::Token storedCompletion;
    abi::Token storedExecution;
    Submit storedSubmit;
    Fail storedFail;
    FailDetails storedFailDetails;
    // The IDL identity of the operation, a literal in the generated glue.
    std::string_view storedOperation;
};

}  // namespace polyglue

#endif
