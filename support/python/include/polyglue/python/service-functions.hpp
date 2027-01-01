#ifndef POLYGLUE_PYTHON_SERVICE_FUNCTIONS_HPP
#define POLYGLUE_PYTHON_SERVICE_FUNCTIONS_HPP

#include <Python.h>
#include <polyglue/service.h>

#include <array>
#include <cstdint>
#include <polyglue/owner.hpp>
#include <polyglue/python/guard.hpp>
#include <polyglue/python/interface-type.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/unlocked.hpp>
#include <polyglue/runtime-call.hpp>

namespace polyglue::python {

// The functions of ServiceRegistry, whose key is the public class of an interface.
class ServiceFunctions {
   public:
    static constexpr std::array<PyMethodDef, 4> all() noexcept {
        return {{{"service_get", ServiceFunctions::get, METH_O, nullptr}, {"service_set", ServiceFunctions::set, METH_VARARGS, nullptr}, {"service_clear", ServiceFunctions::clear, METH_O, nullptr}, {"service_contains", ServiceFunctions::contains, METH_O, nullptr}}};
    }

    static void store(const InterfaceType& interface, PyObject* implementation) {
        const auto owner = interface.lend(implementation);
        detail::RuntimeCall runtime;
        runtime.require(Unlocked::call(polyglue_service_set, interface.key(), owner.token(), runtime.details()));
    }

   private:
    static const InterfaceType& interface(PyObject* type) {
        const auto* found = PyType_Check(type) != 0 ? InterfaceType::find(type) : nullptr;

        if (found == nullptr) {
            PyErr_Format(PyExc_TypeError, "Expected the class of an interface, got %R", type);
            throw Raised();
        }

        return *found;
    }

    static PyObject* get(PyObject*, PyObject* type) noexcept {
        // clang-format off
        return Guard::run("ServiceRegistry.get", [&] {
            const auto& service = interface(type);
            abi::Token owner{};
            detail::RuntimeCall runtime;
            runtime.require(polyglue_service_get(service.key(), &owner, runtime.details()));
            return service.adopt(detail::Owner(owner));
        });
        // clang-format on
    }

    static PyObject* set(PyObject*, PyObject* arguments) noexcept {
        // clang-format off
        return Guard::run("ServiceRegistry.set", [&] {
            PyObject* type = nullptr;
            PyObject* implementation = nullptr;
            Raised::check(PyArg_ParseTuple(arguments, "OO", &type, &implementation) != 0);
            store(interface(type), implementation);
            return Ref::borrow(Py_None);
        });
        // clang-format on
    }

    static PyObject* clear(PyObject*, PyObject* type) noexcept {
        // clang-format off
        return Guard::run("ServiceRegistry.clear", [&] {
            detail::RuntimeCall runtime;
            runtime.require(Unlocked::call(polyglue_service_clear, interface(type).key(), runtime.details()));
            return Ref::borrow(Py_None);
        });
        // clang-format on
    }

    static PyObject* contains(PyObject*, PyObject* type) noexcept {
        // clang-format off
        return Guard::run("ServiceRegistry.contains", [&] {
            std::uint8_t present = 0;
            detail::RuntimeCall runtime;
            runtime.require(polyglue_service_contains(interface(type).key(), &present, runtime.details()));
            return Ref::borrow(present != 0 ? Py_True : Py_False);
        });
        // clang-format on
    }
};

}  // namespace polyglue::python

#endif
