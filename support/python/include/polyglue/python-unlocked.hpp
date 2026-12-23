#ifndef POLYGLUE_PYTHON_UNLOCKED_HPP
#define POLYGLUE_PYTHON_UNLOCKED_HPP

#include <Python.h>

#include <utility>

namespace polyglue::python {

// Gives up the interpreter lock while native code runs that may call foreign code, which can wait for a thread that needs the lock. The calling thread holds the lock before and after.
class Unlocked {
   public:
    Unlocked() noexcept : storedThread(PyEval_SaveThread()) {}

    Unlocked(const Unlocked&) = delete;
    Unlocked& operator=(const Unlocked&) = delete;

    ~Unlocked() {
        PyEval_RestoreThread(storedThread);
    }

    // Calls a native function without the interpreter lock.
    template <typename Function, typename... Arguments>
    static auto call(Function function, Arguments&&... arguments) noexcept {
        const Unlocked unlocked;
        return function(std::forward<Arguments>(arguments)...);
    }

    // Clears a native value without the interpreter lock, as the deleter of the pointer that owns it.
    template <auto Clear, typename Value>
    static void clear(Value* value) noexcept {
        const Unlocked unlocked;
        (void)Clear(value);
    }

   private:
    PyThreadState* storedThread;
};

}  // namespace polyglue::python

#endif
