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
    using Submit = pg_status (*)(pg_token, T*) noexcept;
    using Fail = pg_status (*)(pg_token, pg_status);

    Completion(pg_token completion, pg_token execution, Submit submit, Fail fail) noexcept : completion_(completion), execution_(execution), submit_(submit), fail_(fail) {}

    Completion(Completion&& other) noexcept : completion_(std::exchange(other.completion_, {})), execution_(std::exchange(other.execution_, {})), submit_(other.submit_), fail_(other.fail_) {}

    ~Completion() { finish(); }

    [[nodiscard]] bool valid() const noexcept { return execution_.ticket != 0; }

    template <typename Value = T>
        requires std::same_as<Value, T> && (!std::is_void_v<T>) && std::copy_constructible<Value>
    pg_status complete(const Value& value) const noexcept {
        return valid() ? submit_(completion_, const_cast<Value*>(&value)) : PG_INVALID_STATE;
    }

    template <typename Value = T>
        requires std::same_as<Value, T> && (!std::is_void_v<T>)
    pg_status complete(Value&& value) const noexcept {
        return valid() ? submit_(completion_, &value) : PG_INVALID_STATE;
    }

    pg_status complete() const noexcept
        requires std::is_void_v<T>
    {
        return valid() ? submit_(completion_, nullptr) : PG_INVALID_STATE;
    }

    pg_status fail(pg_status status) const noexcept {
        return valid() ? fail_(completion_, status) : PG_INVALID_STATE;
    }

    [[nodiscard]] bool cancelled() const noexcept {
        std::uint8_t cancelled = 0;
        return valid() && pg_async_execution_cancelled(execution_, &cancelled) == PG_OK && cancelled != 0;
    }

   private:
    void finish() noexcept {
        if (valid()) {
            pg_async_execution_end(execution_);
            pg_async_execution_release(execution_);
            pg_async_completion_release(completion_);
        }
    }

    pg_token completion_;
    pg_token execution_;
    Submit submit_;
    Fail fail_;
};

}  // namespace polyglue

#endif
