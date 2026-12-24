#ifndef POLYGLUE_PYTHON_MODULES_HPP
#define POLYGLUE_PYTHON_MODULES_HPP

#include <Python.h>

#include <polyglue/python-cancellation.hpp>
#include <polyglue/python-data.hpp>
#include <polyglue/python-host.hpp>
#include <polyglue/python-interpreter.hpp>
#include <polyglue/python-job.hpp>
#include <polyglue/python-observers.hpp>
#include <polyglue/python-ref.hpp>
#include <polyglue/python-streams.hpp>
#include <polyglue/python-weak.hpp>
#include <utility>
#include <vector>

namespace polyglue::python {

// The glue of every module linked into the app binary. Each glue registers its module definition while the binary loads, and the binary's init function adds one submodule per glue, named after its module, to a module that holds the functions of the support runtime.
class Modules {
   public:
    static bool add(const char* name, PyModuleDef* definition) {
        Modules::registered().emplace_back(name, definition);
        return true;
    }

    // Native threads enter Python through the main interpreter, and the state of the glue is one per process, so another interpreter cannot load the binary.
    static PyObject* create(const char* binary) noexcept {
        if (PyInterpreterState_Get() != PyInterpreterState_Main()) {
            PyErr_Format(PyExc_ImportError, "The PolyGlue app binary %s loads only in the main Python interpreter, not in a subinterpreter", binary);
            return nullptr;
        }

        static PyModuleDef definition = {PyModuleDef_HEAD_INIT, binary, nullptr, 0, Modules::methods, nullptr, nullptr, nullptr, nullptr};
        auto module = Ref::steal(PyModule_Create(&definition));

        if (!module || !Interpreter::watch()) {
            return nullptr;
        }

        for (const auto& [name, glue] : Modules::registered()) {
            const auto submodule = Ref::steal(PyModule_Create(glue));

            if (!submodule || PyModule_AddObjectRef(module.get(), name, submodule.get()) != 0) {
                return nullptr;
            }
        }

        return module.release();
    }

   private:
    // The functions of the support runtime: the attachment, cancellation sources and tokens, shared buffers, the jobs of async operations Python implements, stream subscriptions and weak references.
    static inline PyMethodDef methods[] = {
        {"cancel_source_create", Cancellation::sourceCreate, METH_NOARGS, nullptr},
        {"cancel_source_token", Cancellation::sourceToken, METH_O, nullptr},
        {"cancel_source_request", Cancellation::sourceRequest, METH_O, nullptr},
        {"cancel_source_release", Cancellation::sourceRelease, METH_O, nullptr},
        {"cancel_token_requested", Cancellation::tokenRequested, METH_O, nullptr},
        {"cancel_token_retain", Cancellation::tokenRetain, METH_O, nullptr},
        {"cancel_token_release", Cancellation::tokenRelease, METH_O, nullptr},
        {"async_cancel", Cancellation::operation, METH_O, nullptr},
        {"host_close", Host::close, METH_O, nullptr},
        {"host_hold", Host::holdTicket, METH_O, nullptr},
        {"service_observation_close", Observers::close, METH_O, nullptr},
        {"data_allocate", Data::allocate, METH_O, nullptr},
        {"data_copy", Data::copy, METH_O, nullptr},
        {"data_size", Data::size, METH_O, nullptr},
        {"data_retain", Data::retain, METH_O, nullptr},
        {"data_slice", Data::slice, METH_VARARGS, nullptr},
        {"data_read", Data::read, METH_O, nullptr},
        {"data_write", Data::write, METH_VARARGS, nullptr},
        {"data_copy_count", Data::copyCount, METH_NOARGS, nullptr},
        {"data_release", Data::release, METH_O, nullptr},
        {"job_cancelled", Job::cancelled, METH_O, nullptr},
        {"job_finish", Job::finish, METH_VARARGS, nullptr},
        {"stream_subscribe", Streams::subscribe, METH_O, nullptr},
        {"stream_request", Streams::request, METH_VARARGS, nullptr},
        {"stream_watch", Streams::watch, METH_VARARGS, nullptr},
        {"stream_cancel", Streams::cancel, METH_O, nullptr},
        {"stream_release", Streams::release, METH_O, nullptr},
        {"stream_create", Streams::create, METH_NOARGS, nullptr},
        {"stream_producer_watch", Streams::producerWatch, METH_VARARGS, nullptr},
        {"stream_producer_cancel_watch", Streams::producerCancelWatch, METH_VARARGS, nullptr},
        {"stream_end", Streams::end, METH_VARARGS, nullptr},
        {"stream_fail", Streams::fail, METH_VARARGS, nullptr},
        {"weak_weaken", Weak::weaken, METH_O, nullptr},
        {"weak_upgrade", Weak::upgrade, METH_O, nullptr},
        {"weak_retain", Weak::retain, METH_O, nullptr},
        {"weak_release", Weak::release, METH_O, nullptr},
        {nullptr, nullptr, 0, nullptr},
    };

    static std::vector<std::pair<const char*, PyModuleDef*>>& registered() {
        static std::vector<std::pair<const char*, PyModuleDef*>> modules;
        return modules;
    }
};

}  // namespace polyglue::python

#endif
