#ifndef POLYGLUE_PYTHON_HOST_CALLS_HPP
#define POLYGLUE_PYTHON_HOST_CALLS_HPP

#include <Python.h>

#include <polyglue/async-completion.hpp>
#include <polyglue/host-object.hpp>
#include <polyglue/python/global.hpp>
#include <polyglue/python/outcall.hpp>
#include <utility>

namespace polyglue::python {

// An implementation written in Python, whichever interface it stands for, so Python gets its own object back. It stands beside the interface of the app and never derives from it, so its names meet no method of the IDL.
class HostCalls : public detail::HostObject {
   public:
    HostCalls(PyObject* object, PyObject* loop) noexcept : storedObject(object), storedLoop(loop) {}

    PyObject* object() const noexcept { return storedObject.get(); }
    PyObject* loop() const noexcept { return storedLoop.get(); }

    template <typename Method, typename... Values>
    typename Method::Result call(const char* method, const Values&... values) const {
        return Outcall<typename Method::Signature>::call(Method::name, object(), method, loop(), values...);
    }

    template <typename Method, typename... Values>
    void start(const char* method, Completion<typename Method::Result> completion, const Values&... values) const {
        Outcall<typename Method::Signature>::start(Method::name, object(), method, loop(), std::move(completion), nullptr, values...);
    }

   private:
    Global storedObject;
    Global storedLoop;
};

}  // namespace polyglue::python

#endif
