#ifndef POLYGLUE_TASK_OUTCOME_HPP
#define POLYGLUE_TASK_OUTCOME_HPP

#include <coroutine>
#include <exception>
#include <polyglue/task-end.hpp>
#include <polyglue/task-meeting.hpp>
#include <polyglue/task-promise-base.hpp>
#include <utility>

namespace polyglue::detail {

// The part of a task that its waiter reads: the failure and where the two meet.
class TaskOutcome : public TaskPromiseBase {
   public:
    TaskEnd final_suspend() const noexcept { return {}; }

    void unhandled_exception() noexcept { storedFailure = std::current_exception(); }

    void expect(std::coroutine_handle<> waiter) noexcept { storedWaiter = waiter; }

    [[nodiscard]] std::coroutine_handle<> waiter() const noexcept { return storedWaiter; }

    [[nodiscard]] TaskMeeting& meeting() noexcept { return storedMeeting; }

   protected:
    void check() {
        if (storedFailure) {
            std::rethrow_exception(std::exchange(storedFailure, nullptr));
        }
    }

   private:
    std::exception_ptr storedFailure;
    std::coroutine_handle<> storedWaiter;
    TaskMeeting storedMeeting;
};

}  // namespace polyglue::detail

#endif
