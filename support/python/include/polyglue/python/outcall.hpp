#ifndef POLYGLUE_PYTHON_OUTCALL_HPP
#define POLYGLUE_PYTHON_OUTCALL_HPP

#include <Python.h>

#include <array>
#include <cstddef>
#include <memory>
#include <polyglue/async.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/python/context.hpp>
#include <polyglue/python/convert.hpp>
#include <polyglue/python/error.hpp>
#include <polyglue/python/gil.hpp>
#include <polyglue/python/handle.hpp>
#include <polyglue/python/import.hpp>
#include <polyglue/python/interpreter.hpp>
#include <polyglue/python/job.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/view.hpp>
#include <polyglue/status.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::python {

template <typename Signature>
class Outcall;

// Calls Python from native code: a method of an object, or the object itself when it is a function. No exception of Python leaves it.
template <typename R, typename... Arguments>
class Outcall<R(Arguments...)> {
   public:
    template <typename... Values>
    static Native<R> call(const char* operation, PyObject* object, const char* method, PyObject* loop, const Values&... values) {
        require(operation);
        const Gil gil;
        Context context;
        const auto answer = invoke(operation, object, method, context, values...);

        if constexpr (!std::is_void_v<R>) {
            try {
                Context result;
                result.loop = loop;
                return Convert<R>::read(answer.get(), result);
            } catch (...) {
                throw Error::refuse(operation);
            }
        }
    }

    // The event loop that was running when Python handed the object over runs the call.
    template <typename... Values>
    static void start(const char* operation, PyObject* object, const char* method, PyObject* loop, Completion<Native<R>> completion, std::shared_ptr<const void> scope, const Values&... values) {
        require(operation);
        const Gil gil;

        try {
            Context context;
            const auto function = target(object, method);
            const auto arguments = Raised::require(PyTuple_New(sizeof...(Arguments)));
            Py_ssize_t index = 0;
            (PyTuple_SET_ITEM(arguments.get(), index++, Convert<Arguments>::write(values, context).release()), ...);
            const auto job = Handle<Job>::create(std::make_unique<JobAnswer<R>>(operation, loop, std::move(completion), std::move(scope)));
            (void)Raised::require(PyObject_CallMethod(Import<"polyglue_support.async_job", "AsyncJob">::get(), "start", "OOOO", loop, job.get(), function.get(), arguments.get()));
        } catch (const Raised&) {
            throw Error::take(operation);
        }
    }

   private:
    static void require(const char* operation) {
        if (!Interpreter::running()) {
            throw detail::Failure::make(Status::HostLost, operation, "provider", "Python has stopped");
        }
    }

    static Ref target(PyObject* object, const char* method) { return method == nullptr ? Ref::borrow(object) : Raised::require(PyObject_GetAttrString(object, method)); }

    template <typename... Values>
    static Ref invoke(const char* operation, PyObject* object, const char* method, Context& context, const Values&... values) {
        try {
            const auto function = target(object, method);
            const std::array<Ref, sizeof...(Arguments)> held{Convert<Arguments>::write(values, context)...};
            std::array<PyObject*, sizeof...(Arguments) + 1> arguments{};

            for (std::size_t index = 0; index < held.size(); ++index) {
                arguments[index] = held[index].get();
            }

            return Raised::require(PyObject_Vectorcall(function.get(), arguments.data(), held.size(), nullptr));
        } catch (const Raised&) {
            throw Error::take(operation);
        }
    }
};

}  // namespace polyglue::python

#endif
