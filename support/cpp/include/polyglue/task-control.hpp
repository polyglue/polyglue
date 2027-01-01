#ifndef POLYGLUE_TASK_CONTROL_HPP
#define POLYGLUE_TASK_CONTROL_HPP

#include <coroutine>
#include <functional>
#include <mutex>
#include <utility>

namespace polyglue {

// Runs a function on a thread of the app, now or later. It runs each function once. It may refuse the first function of a task with an exception, and it must not throw after that.
using TaskExecutor = std::function<void(std::function<void()>)>;

namespace detail {

// What a chain of tasks shares: where it continues and the one wait that a cancellation ends. The tasks of a chain run one after another, so one wait at a time is enough.
class TaskControl {
   public:
    explicit TaskControl(TaskExecutor executor) noexcept : storedExecutor(std::move(executor)) {}

    void resume(std::coroutine_handle<> waiter) const {
        if (!storedExecutor) {
            waiter.resume();
            return;
        }

        // clang-format off
        storedExecutor([waiter] { waiter.resume(); });
        // clang-format on
    }

    [[nodiscard]] bool stopped() const {
        const std::lock_guard lock(storedMutex);
        return storedStopped;
    }

    // Ends the wait outside the lock, because that can run code of the app.
    void stop() {
        std::function<void()> wait;

        {
            const std::lock_guard lock(storedMutex);
            storedStopped = true;
            wait.swap(storedWait);
        }

        if (wait) {
            wait();
        }
    }

    // Keeps the function that ends the current wait, or runs it at once when the cancellation came first. The one of an earlier wait does nothing any more, because its future gave its result.
    void arm(std::function<void()> wait) {
        {
            const std::lock_guard lock(storedMutex);

            if (!storedStopped) {
                storedWait.swap(wait);
                return;
            }
        }

        wait();
    }

   private:
    const TaskExecutor storedExecutor;
    mutable std::mutex storedMutex;
    std::function<void()> storedWait;
    bool storedStopped = false;
};

}  // namespace detail

}  // namespace polyglue

#endif
