#ifndef POLYGLUE_PYTHON_BINARY_HPP
#define POLYGLUE_PYTHON_BINARY_HPP

#include <Python.h>

#include <polyglue/python/async-functions.hpp>
#include <polyglue/python/creator.hpp>
#include <polyglue/python/data-functions.hpp>
#include <polyglue/python/function-set.hpp>
#include <polyglue/python/guard.hpp>
#include <polyglue/python/interpreter.hpp>
#include <polyglue/python/module.hpp>
#include <polyglue/python/object-functions.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/service-functions.hpp>
#include <polyglue/python/weak-functions.hpp>

namespace polyglue::python {

// The extension module of the app binary: the functions of the support, and the ones of every generated module under its name. It has two phases, so Python never registers it under a name that belongs to a generated package.
class Binary {
   public:
    static PyObject* create(const char* name) noexcept {
        static PyModuleDef_Slot slots[] = {{Py_mod_exec, reinterpret_cast<void*>(Binary::fill)}, {0, nullptr}};
        static PyModuleDef definition = {PyModuleDef_HEAD_INIT, name, nullptr, 0, nullptr, slots, nullptr, nullptr, nullptr};
        return PyModuleDef_Init(&definition);
    }

   private:
    static int fill(PyObject* binary) noexcept {
        // clang-format off
        const auto filled = Ref::steal(Guard::run("PolyGlue", [&] {
            // Native threads enter Python through the main interpreter, and the native state is one per process, so another interpreter cannot load the binary.
            if (PyInterpreterState_Get() != PyInterpreterState_Main()) {
                PyErr_Format(PyExc_ImportError, "The PolyGlue app binary %s loads only in the main Python interpreter, not in a subinterpreter", PyModule_GetName(binary));
                throw Raised();
            }

            add<ObjectFunctions>(binary);
            add<DataFunctions>(binary);
            add<WeakFunctions>(binary);
            add<ServiceFunctions>(binary);
            add<AsyncFunctions>(binary);
            Raised::check(PyModule_AddObjectRef(binary, "modules", modules().get()) == 0);
            Raised::check(Interpreter::watch());
            Creator::bind();
            return Ref::borrow(Py_None);
        }));
        // clang-format on
        return filled ? 0 : -1;
    }

    template <typename Functions>
    static void add(PyObject* binary) {
        static auto functions = Functions::all();

        for (auto& function : functions) {
            Raised::check(PyModule_AddObjectRef(binary, function.ml_name, Raised::require(PyCFunction_New(&function, nullptr)).get()) == 0);
        }
    }

    // The contract and the functions of each generated module.
    static Ref modules() {
        auto result = Raised::require(PyDict_New());

        for (const auto& [name, module] : Module::all()) {
            const auto functions = Raised::require(PyDict_New());

            for (const auto* set : FunctionSet::all()) {
                if (set->module() != name) {
                    continue;
                }

                for (auto& entry : set->functions()) {
                    const auto function = entry.function();
                    Raised::check(PyDict_SetItemString(functions.get(), entry.definition.ml_name, function.get()) == 0);
                }
            }

            const auto linked = Raised::require(Py_BuildValue("(sO)", module->contract(), functions.get()));
            Raised::check(PyDict_SetItemString(result.get(), name.data(), linked.get()) == 0);
        }

        return result;
    }
};

}  // namespace polyglue::python

#endif
