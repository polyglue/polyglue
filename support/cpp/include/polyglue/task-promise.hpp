#ifndef POLYGLUE_TASK_PROMISE_HPP
#define POLYGLUE_TASK_PROMISE_HPP

#include <concepts>
#include <optional>
#include <polyglue/task-outcome.hpp>
#include <type_traits>
#include <utility>

namespace polyglue {

template <typename T>
    requires(!std::is_reference_v<T>)
class Task;

namespace detail {

// Keeps the value of a task until its waiter takes it.
template <typename T>
class TaskPromise final : public TaskOutcome {
   public:
    Task<T> get_return_object() noexcept;

    template <typename Value = T>
        requires std::constructible_from<T, Value>
    void return_value(Value&& value) {
        storedValue.emplace(std::forward<Value>(value));
    }

    T take() {
        check();
        return std::move(*storedValue);
    }

   private:
    std::optional<T> storedValue;
};

template <>
class TaskPromise<void> final : public TaskOutcome {
   public:
    Task<void> get_return_object() noexcept;

    void return_void() const noexcept {}

    void take() { check(); }
};

}  // namespace detail

}  // namespace polyglue

#endif
