#ifndef POLYGLUE_PYTHON_PENDING_HPP
#define POLYGLUE_PYTHON_PENDING_HPP

#include <Python.h>

#include <memory>
#include <optional>
#include <polyglue/async.hpp>
#include <polyglue/python/context.hpp>
#include <polyglue/python/convert.hpp>
#include <polyglue/python/error.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/signal.hpp>
#include <polyglue/python/unlocked.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::python {

// An async call that Python started and waits for, whatever it returns.
class Pending {
   public:
    virtual ~Pending() = default;
    virtual void watch(PyObject* signal) = 0;
    virtual void cancel() = 0;
    virtual Ref result() = 0;
};

template <typename R>
class PendingCall final : public Pending {
   public:
    PendingCall(const char* operation, Future<Native<R>> future) noexcept : storedOperation(operation), storedFuture(std::move(future)) {}

    void watch(PyObject* signal) override {
        const auto ready = Signal::function(signal);
        const Unlocked unlocked;
        storedFuture.watch(ready);
    }

    void cancel() override {
        const Unlocked unlocked;
        (void)storedFuture.cancel();
    }

    Ref result() override {
        if constexpr (std::is_void_v<R>) {
            const Unlocked unlocked;
            take();
        } else {
            auto value = Unlocked::call([&] { return std::make_unique<Native<R>>(take()); });

            try {
                Context context;
                return Convert<R>::write(*value, context);
            } catch (...) {
                throw Error::refuse(storedOperation);
            }
        }

        return Ref::borrow(Py_None);
    }

   private:
    Native<R> take() {
        try {
            return storedFuture.get();
        } catch (...) {
            throw detail::Failure::current(storedOperation, "call");
        }
    }

    const char* storedOperation;
    Future<Native<R>> storedFuture;
};

}  // namespace polyglue::python

#endif
