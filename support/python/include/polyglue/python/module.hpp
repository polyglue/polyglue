#ifndef POLYGLUE_PYTHON_MODULE_HPP
#define POLYGLUE_PYTHON_MODULE_HPP

#include <Python.h>

#include <map>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <string_view>

namespace polyglue::python {

// The native part of one generated module, which enters the app binary while it loads.
class Module {
   public:
    Module(std::string_view name, const char* contract, const char* native) : storedContract(contract), storedNative(native) { modules().emplace(name, this); }

    static const Module& named(std::string_view name) { return *modules().at(name); }

    static const std::map<std::string_view, const Module*>& all() { return modules(); }

    const char* contract() const noexcept { return storedContract; }

    // Loads the native functions into the generated package, which fails when it comes from another version of the IDL.
    void load() const {
        const auto package = Raised::require(PyImport_ImportModule(storedNative));
        const auto native = Raised::require(PyObject_GetAttrString(package.get(), "native"));
        (void)Raised::require(PyObject_CallMethod(native.get(), "load", nullptr));
    }

   private:
    static std::map<std::string_view, const Module*>& modules() {
        static std::map<std::string_view, const Module*> stored;
        return stored;
    }

    const char* storedContract;
    const char* storedNative;
};

}  // namespace polyglue::python

#endif
