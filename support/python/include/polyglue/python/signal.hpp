#ifndef POLYGLUE_PYTHON_SIGNAL_HPP
#define POLYGLUE_PYTHON_SIGNAL_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <functional>
#include <memory>
#include <polyglue/python/gil.hpp>
#include <polyglue/python/global.hpp>
#include <polyglue/python/interpreter.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/runtime-call.hpp>

namespace polyglue::python {

// Calls a Python function once, from whichever thread has the news. A signal the runtime drops calls it too, so no task waits for ever.
class Signal {
   public:
    explicit Signal(PyObject* function) noexcept : storedFunction(function) {}

    Signal(const Signal&) = delete;
    Signal& operator=(const Signal&) = delete;

    ~Signal() { notify(); }

    void notify() noexcept {
        if (storedNotified || !Interpreter::running()) {
            return;
        }

        storedNotified = true;
        const Gil gil;
        const auto answer = Ref::steal(PyObject_CallNoArgs(storedFunction.get()));

        if (!answer) {
            PyErr_WriteUnraisable(storedFunction.get());
        }
    }

    // The signal as a function of the C++ API.
    static std::function<void()> function(PyObject* callable) {
        return [signal = std::make_shared<Signal>(callable)] { signal->notify(); };
    }

    // Gives the signal to a watch of the C ABI, which owns it from then on.
    static void watch(PyObject* callable, abi::Token ticket, abi::Status (*arm)(abi::Token, abi::Notification*, abi::ErrorDetails**)) {
        auto signal = std::make_unique<Signal>(callable);
        abi::Notification notification{signal.get(), Signal::run, Signal::destroy};
        detail::RuntimeCall runtime;
        runtime.require(arm(ticket, &notification, runtime.details()));
        (void)signal.release();
    }

   private:
    static void POLYGLUE_CALL run(void* signal) noexcept { static_cast<Signal*>(signal)->notify(); }
    static void POLYGLUE_CALL destroy(void* signal) noexcept { const std::unique_ptr<Signal> owned(static_cast<Signal*>(signal)); }

    Global storedFunction;
    bool storedNotified = false;
};

}  // namespace polyglue::python

#endif
