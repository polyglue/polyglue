#ifndef POLYGLUE_PYTHON_JOB_HPP
#define POLYGLUE_PYTHON_JOB_HPP

#include <Python.h>

#include <memory>
#include <optional>
#include <polyglue/async.hpp>
#include <polyglue/python/context.hpp>
#include <polyglue/python/convert.hpp>
#include <polyglue/python/error.hpp>
#include <polyglue/python/global.hpp>
#include <polyglue/python/unlocked.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::python {

// An async call that Python code answers, whatever it returns. It ends once, and a later answer changes nothing.
class Job {
   public:
    virtual ~Job() = default;
    virtual bool cancelled() const = 0;
    virtual void complete(PyObject* result) = 0;
    virtual void fail(PyObject* exception) = 0;
};

template <typename R>
class JobAnswer final : public Job {
   public:
    // The scope keeps the callbacks lent to the call until it ends.
    JobAnswer(const char* operation, PyObject* loop, Completion<Native<R>> completion, std::shared_ptr<const void> scope) : storedOperation(operation), storedLoop(loop), storedCall(Call{std::move(scope), std::move(completion)}) {}

    bool cancelled() const override { return !storedCall || storedCall->completion.cancelled(); }

    void complete(PyObject* result) override {
        if constexpr (std::is_void_v<R>) {
            finish([](const Completion<void>& completion) { (void)completion.complete(); });
        } else {
            std::optional<Native<R>> value;

            try {
                Context context;
                context.loop = storedLoop.get();
                value.emplace(Convert<R>::read(result, context));
            } catch (...) {
                finish(Error::refuse(storedOperation));
                return;
            }

            finish([&](const Completion<Native<R>>& completion) { (void)completion.complete(std::move(*value)); });
        }
    }

    void fail(PyObject* exception) override { finish(Error::describe(exception, storedOperation)); }

   private:
    struct Call {
        std::shared_ptr<const void> scope;
        Completion<Native<R>> completion;
    };

    void finish(const RuntimeError& error) {
        const auto failure = Error::terminal(error);
        finish([&](const Completion<Native<R>>& completion) { (void)completion.fail(failure.status(), failure.details().message()); });
    }

    // The caller continues on this thread, so the interpreter lock is free meanwhile.
    template <typename Answer>
        requires std::invocable<Answer, const Completion<Native<R>>&>
    void finish(Answer answer) {
        auto call = std::exchange(storedCall, std::nullopt);
        const Unlocked unlocked;

        if (call) {
            answer(call->completion);
            call.reset();
        }
    }

    const char* storedOperation;
    Global storedLoop;
    std::optional<Call> storedCall;
};

}  // namespace polyglue::python

#endif
