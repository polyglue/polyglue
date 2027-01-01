#ifndef POLYGLUE_TASK_HPP
#define POLYGLUE_TASK_HPP

#include <concepts>
#include <coroutine>
#include <exception>
#include <memory>
#include <optional>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <polyglue/task-control.hpp>
#include <polyglue/task-promise-base.hpp>
#include <polyglue/task-promise.hpp>
#include <polyglue/task-root.hpp>
#include <type_traits>
#include <utility>
#include <variant>

namespace polyglue {

// A coroutine of the app. Nothing of it runs until another task awaits it or until start or detach begins it, and it creates no thread.
// It returns a value, because a reference can end before its caller reads it.
template <typename T = void>
    requires(!std::is_reference_v<T>)
class [[nodiscard]] Task {
   public:
    using promise_type = detail::TaskPromise<T>;

    Task(Task&& other) noexcept : storedHandle(std::exchange(other.storedHandle, nullptr)) {}
    Task& operator=(Task&&) = delete;

    ~Task() {
        if (storedHandle) {
            storedHandle.destroy();
        }
    }

    // Runs the task and finishes the call with its result or its failure. When the caller cancels, the call the task waits for is cancelled too.
    // With an executor, the task begins there and returns there after every future that suspended it. Without one, it continues on the thread that completes each future.
    // It uses the one onCancel of the completion, so it refuses a completion that already has a stop.
    void start(Completion<T> completion, TaskExecutor executor = {}) && {
        const auto control = std::make_shared<detail::TaskControl>(std::move(executor));
        // clang-format off
        const auto watched = completion.onCancel([control] { control->stop(); });
        // clang-format on

        if (watched != Status::Ok) {
            throw RuntimeError(watched);
        }

        finish(std::move(*this), std::move(completion)).start(control);
    }

    // Runs a task that nobody waits for or cancels. It handles its own failures, and one that escapes ends the program, as in a std::thread.
    void detach(TaskExecutor executor = {}) &&
        requires std::is_void_v<T>
    {
        run(std::move(*this)).start(std::make_shared<detail::TaskControl>(std::move(executor)));
    }

    // Only another task can await a task, and only a temporary or a moved one, because it runs once.
    auto operator co_await() && noexcept { return Await(std::exchange(storedHandle, nullptr)); }

   private:
    friend promise_type;

    // Runs a task for its waiter and owns its frame, which ends with the expression that awaits it.
    class Await {
       public:
        explicit Await(std::coroutine_handle<promise_type> task) noexcept : storedTask(task) {}
        Await(const Await&) = delete;
        Await& operator=(const Await&) = delete;

        ~Await() {
            if (storedTask) {
                storedTask.destroy();
            }
        }

        bool await_ready() const {
            if (!storedTask) {
                throw RuntimeError(Status::InvalidState);
            }

            return false;
        }

        template <std::derived_from<detail::TaskPromiseBase> Promise>
        bool await_suspend(std::coroutine_handle<Promise> waiter) const {
            auto& promise = storedTask.promise();
            promise.adopt(waiter.promise().control());
            promise.expect(waiter);
            storedTask.resume();
            return !promise.meeting().arrive();
        }

        T await_resume() const { return storedTask.promise().take(); }

       private:
        std::coroutine_handle<promise_type> storedTask;
    };

    explicit Task(std::coroutine_handle<promise_type> handle) noexcept : storedHandle(handle) {}

    // The frame of the task ends before its caller hears the result, so nothing it holds outlives the call.
    static detail::TaskRoot finish(Task task, Completion<T> completion) {
        std::optional<std::conditional_t<std::is_void_v<T>, std::monostate, T>> value;
        std::exception_ptr failure;

        try {
            if constexpr (std::is_void_v<T>) {
                co_await std::move(task);
            } else {
                value.emplace(co_await std::move(task));
            }
        } catch (...) {
            failure = std::current_exception();
        }

        if (failure) {
            detail::AsyncAbi::fail(completion, std::move(failure));
        } else if constexpr (std::is_void_v<T>) {
            (void)completion.complete();
        } else {
            (void)completion.complete(std::move(*value));
        }
    }

    static detail::TaskRoot run(Task task) { co_await std::move(task); }

    std::coroutine_handle<promise_type> storedHandle;
};

namespace detail {

template <typename T>
Task<T> TaskPromise<T>::get_return_object() noexcept {
    return Task<T>(std::coroutine_handle<TaskPromise>::from_promise(*this));
}

inline Task<void> TaskPromise<void>::get_return_object() noexcept {
    return Task<void>(std::coroutine_handle<TaskPromise>::from_promise(*this));
}

}  // namespace detail

}  // namespace polyglue

#endif
