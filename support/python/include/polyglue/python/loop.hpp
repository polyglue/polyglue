#ifndef POLYGLUE_PYTHON_LOOP_HPP
#define POLYGLUE_PYTHON_LOOP_HPP

#include <Python.h>

#include <polyglue/async.hpp>
#include <polyglue/python/import.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/stream-source.hpp>
#include <type_traits>

namespace polyglue::python {

// The event loop of code that Python hands to native code. Only async functions and streams need one.
class Loop {
   public:
    template <typename Result>
    static constexpr bool required() noexcept {
        return Waits<Result>::value;
    }

    // The loop that runs an object or a function of Python. It fails when the calling thread runs none and the object never had one.
    static Ref of(PyObject* object) { return Raised::require(PyObject_CallMethod(Import<"polyglue_support.loop_memory", "LoopMemory">::get(), "loop", "O", object)); }

    // Whether the calling thread runs a loop.
    static bool running() {
        const auto loop = Raised::require(PyObject_CallMethod(Import<"asyncio", "events">::get(), "_get_running_loop", nullptr));
        return loop.get() != Py_None;
    }

    static Ref none() { return Ref::borrow(Py_None); }

   private:
    template <typename Result>
    struct Waits : std::false_type {};

    template <typename T>
    struct Waits<Future<T>> : std::true_type {};

    template <typename T>
    struct Waits<StreamSource<T>> : std::true_type {};
};

}  // namespace polyglue::python

#endif
