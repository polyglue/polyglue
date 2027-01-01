#ifndef POLYGLUE_TASK_PROMISE_BASE_HPP
#define POLYGLUE_TASK_PROMISE_BASE_HPP

#include <coroutine>
#include <memory>
#include <polyglue/async-future.hpp>
#include <polyglue/task-control.hpp>
#include <polyglue/task-wait.hpp>
#include <utility>

namespace polyglue::detail {

// What every coroutine of a chain has: a lazy start, the control of the chain and waits that a cancellation ends.
class TaskPromiseBase {
   public:
    std::suspend_always initial_suspend() const noexcept { return {}; }

    // A future gives its result once, so a wait takes it, also from a variable.
    template <typename T>
    TaskWait<T> await_transform(Future<T>&& future) const {
        return TaskWait<T>(std::move(future), storedControl);
    }

    template <typename T>
    TaskWait<T> await_transform(Future<T>& future) const {
        return TaskWait<T>(std::move(future), storedControl);
    }

    template <typename Awaitable>
    Awaitable&& await_transform(Awaitable&& awaitable) const noexcept {
        return std::forward<Awaitable>(awaitable);
    }

    void adopt(std::shared_ptr<TaskControl> control) noexcept { storedControl = std::move(control); }

    [[nodiscard]] const std::shared_ptr<TaskControl>& control() const noexcept { return storedControl; }

   private:
    std::shared_ptr<TaskControl> storedControl;
};

}  // namespace polyglue::detail

#endif
