#ifndef POLYGLUE_PYTHON_ASYNC_FUNCTIONS_HPP
#define POLYGLUE_PYTHON_ASYNC_FUNCTIONS_HPP

#include <Python.h>

#include <array>
#include <polyglue/python/guard.hpp>
#include <polyglue/python/handle.hpp>
#include <polyglue/python/job.hpp>
#include <polyglue/python/pending.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/stream-reader.hpp>
#include <polyglue/python/stream-writer.hpp>
#include <type_traits>

namespace polyglue::python {

// The functions of the async calls and streams that the event loops of Python run.
class AsyncFunctions {
   public:
    static constexpr std::array<PyMethodDef, 15> all() noexcept {
        return {{
            {"async_watch", AsyncFunctions::pair<Pending, &Pending::watch>, METH_VARARGS, nullptr},
            {"async_cancel", AsyncFunctions::single<Pending, &Pending::cancel>, METH_O, nullptr},
            {"async_result", AsyncFunctions::single<Pending, &Pending::result>, METH_O, nullptr},
            {"job_cancelled", AsyncFunctions::single<Job, &Job::cancelled>, METH_O, nullptr},
            {"job_complete", AsyncFunctions::pair<Job, &Job::complete>, METH_VARARGS, nullptr},
            {"job_fail", AsyncFunctions::pair<Job, &Job::fail>, METH_VARARGS, nullptr},
            {"stream_watch", AsyncFunctions::pair<StreamReader, &StreamReader::watch>, METH_VARARGS, nullptr},
            {"stream_next", AsyncFunctions::single<StreamReader, &StreamReader::next>, METH_O, nullptr},
            {"stream_close", AsyncFunctions::single<StreamReader, &StreamReader::close>, METH_O, nullptr},
            {"producer_offer", AsyncFunctions::pair<StreamWriter, &StreamWriter::offer>, METH_VARARGS, nullptr},
            {"producer_push", AsyncFunctions::single<StreamWriter, &StreamWriter::push>, METH_O, nullptr},
            {"producer_watch", AsyncFunctions::pair<StreamWriter, &StreamWriter::watch>, METH_VARARGS, nullptr},
            {"producer_on_cancel", AsyncFunctions::pair<StreamWriter, &StreamWriter::onCancel>, METH_VARARGS, nullptr},
            {"producer_end", AsyncFunctions::single<StreamWriter, &StreamWriter::end>, METH_O, nullptr},
            {"producer_fail", AsyncFunctions::pair<StreamWriter, &StreamWriter::fail>, METH_VARARGS, nullptr},
        }};
    }

   private:
    template <typename Call>
    static Ref answer(Call call) {
        using Result = decltype(call());

        if constexpr (std::is_void_v<Result>) {
            call();
            return Ref::borrow(Py_None);
        } else if constexpr (std::is_same_v<Result, bool>) {
            return Ref::borrow(call() ? Py_True : Py_False);
        } else {
            return call();
        }
    }

    // Calls a function of the native value behind a handle.
    template <typename T, auto Function>
    static PyObject* single(PyObject*, PyObject* handle) noexcept {
        return Guard::run("", [&] { return answer([&] { return (Handle<T>::get(handle).*Function)(); }); });
    }

    template <typename T, auto Function>
    static PyObject* pair(PyObject*, PyObject* arguments) noexcept {
        // clang-format off
        return Guard::run("", [&] {
            PyObject* handle = nullptr;
            PyObject* argument = nullptr;
            Raised::check(PyArg_ParseTuple(arguments, "OO", &handle, &argument) != 0);
            return answer([&] { return (Handle<T>::get(handle).*Function)(argument); });
        });
        // clang-format on
    }
};

}  // namespace polyglue::python

#endif
