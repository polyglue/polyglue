#ifndef POLYGLUE_TASK_END_HPP
#define POLYGLUE_TASK_END_HPP

#include <coroutine>

namespace polyglue::detail {

// The last step of a task. It keeps the result in the frame, which belongs to the waiter, and continues the waiter when that one already suspended.
class TaskEnd {
   public:
    bool await_ready() const noexcept { return false; }

    template <typename Promise>
    void await_suspend(std::coroutine_handle<Promise> ended) const noexcept {
        auto& promise = ended.promise();
        const auto waiter = promise.waiter();

        if (promise.meeting().arrive()) {
            waiter.resume();
        }
    }

    void await_resume() const noexcept {}
};

}  // namespace polyglue::detail

#endif
