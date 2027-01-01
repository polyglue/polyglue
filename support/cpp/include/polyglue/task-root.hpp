#ifndef POLYGLUE_TASK_ROOT_HPP
#define POLYGLUE_TASK_ROOT_HPP

#include <coroutine>
#include <exception>
#include <memory>
#include <polyglue/task-control.hpp>
#include <polyglue/task-promise-base.hpp>
#include <utility>

namespace polyglue::detail {

// The coroutine at the start of a chain. Nobody awaits it, and its frame frees itself when it ends.
class TaskRoot {
   public:
    class promise_type final : public TaskPromiseBase {
       public:
        TaskRoot get_return_object() noexcept { return TaskRoot(std::coroutine_handle<promise_type>::from_promise(*this)); }
        std::suspend_never final_suspend() const noexcept { return {}; }
        void return_void() const noexcept {}
        void unhandled_exception() const noexcept { std::terminate(); }
    };

    TaskRoot(TaskRoot&& other) noexcept : storedHandle(std::exchange(other.storedHandle, nullptr)) {}
    TaskRoot& operator=(TaskRoot&&) = delete;

    ~TaskRoot() {
        if (storedHandle) {
            storedHandle.destroy();
        }
    }

    // The frame owns itself once its first step was accepted. An executor that refuses that step throws here, and the frame ends with everything it holds.
    void start(std::shared_ptr<TaskControl> control) && {
        storedHandle.promise().adopt(control);
        control->resume(storedHandle);
        storedHandle = nullptr;
    }

   private:
    explicit TaskRoot(std::coroutine_handle<promise_type> handle) noexcept : storedHandle(handle) {}

    std::coroutine_handle<promise_type> storedHandle;
};

}  // namespace polyglue::detail

#endif
