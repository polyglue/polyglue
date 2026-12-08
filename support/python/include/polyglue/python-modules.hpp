#ifndef POLYGLUE_PYTHON_MODULES_HPP
#define POLYGLUE_PYTHON_MODULES_HPP

#include <Python.h>

#include <polyglue/python-cancellation.hpp>
#include <polyglue/python-interpreter.hpp>
#include <polyglue/python-ref.hpp>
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

    static PyObject* create(const char* binary) noexcept {
        static PyModuleDef definition = {PyModuleDef_HEAD_INIT, binary, nullptr, 0, Cancellation::methods, nullptr, nullptr, nullptr, nullptr};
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
    static std::vector<std::pair<const char*, PyModuleDef*>>& registered() {
        static std::vector<std::pair<const char*, PyModuleDef*>> modules;
        return modules;
    }
};

}  // namespace polyglue::python

#endif
