#ifndef POLYGLUE_TASK_WAIT_HPP
#define POLYGLUE_TASK_WAIT_HPP

#include <coroutine>
#include <functional>
#include <memory>
#include <polyglue/async-future.hpp>
#include <polyglue/task-control.hpp>
#include <polyglue/task-meeting.hpp>
#include <utility>

namespace polyglue::detail {

// The wait of a task for a future. A stop shares the future, because it can still run on another thread when the task has gone on.
template <typename T>
class TaskWait {
   public:
    TaskWait(Future<T> future, std::shared_ptr<TaskControl> control) : storedFuture(std::make_shared<Future<T>>(std::move(future))), storedControl(std::move(control)) {}

    // A cancelled task ends every call it still waits for, also one whose result is already there.
    bool await_ready() const {
        if (storedControl->stopped()) {
            (void)storedFuture->cancel();
        }

        return storedFuture->await_ready();
    }

    // The stop is armed last, so nothing stays armed when a step before it throws.
    bool await_suspend(std::coroutine_handle<> waiter) {
        // clang-format off
        std::function<void()> stop = [future = storedFuture] { (void)future->cancel(); };
        storedFuture->watch([this, waiter] { finish(waiter); });
        // clang-format on
        storedControl->arm(std::move(stop));
        return !storedMeeting.arrive();
    }

    T await_resume() const { return storedFuture->get(); }

   private:
    // The executor can end the task on its own thread before it returns, so the control stays alive here.
    void finish(std::coroutine_handle<> waiter) {
        if (storedMeeting.arrive()) {
            const auto control = storedControl;
            control->resume(waiter);
        }
    }

    std::shared_ptr<Future<T>> storedFuture;
    std::shared_ptr<TaskControl> storedControl;
    TaskMeeting storedMeeting;
};

}  // namespace polyglue::detail

#endif
