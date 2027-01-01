#ifndef POLYGLUE_PYTHON_INTERFACE_TYPE_HPP
#define POLYGLUE_PYTHON_INTERFACE_TYPE_HPP

#include <Python.h>
#include <polyglue/abi.h>
#include <polyglue/service.h>

#include <map>
#include <polyglue/owner.hpp>
#include <polyglue/python/attachment.hpp>
#include <polyglue/python/method-entry.hpp>
#include <polyglue/python/module.hpp>
#include <polyglue/python/native-object.hpp>
#include <polyglue/python/raised.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace polyglue::python {

// One interface of the IDL: its public class, the class of the objects that call it and the way a Python object implements it.
class InterfaceType {
   public:
    using Host = detail::Owner (*)(PyObject* object);
    using Own = Ref (*)(abi::Token owner);

    // A link names the entry of one C++ interface, which a type of another file finds before this one is made.
    using Link = const InterfaceType*;

    InterfaceType(std::string_view module, const char* file, const char* name, abi::ServiceKey key, Host host, Own own, bool loops, const Link* base, std::span<MethodEntry> methods) : storedModule(module), storedFile(file), storedName(name), storedKey(key), storedHost(host), storedOwn(own), storedLoops(loops), storedBase(base), storedMethods(methods) {
        types().emplace(std::string(file) + "." + name, this);
    }

    InterfaceType(const InterfaceType&) = delete;
    InterfaceType& operator=(const InterfaceType&) = delete;

    // The interface with a name of the IDL.
    static const InterfaceType& named(std::string_view identity) {
        for (const auto& [path, candidate] : types()) {
            const auto name = candidate->storedKey.identity;

            if (std::string_view(reinterpret_cast<const char*>(name.data), static_cast<std::size_t>(name.size)) == identity) {
                return *candidate;
            }
        }

        throw RuntimeError(Status::IncompatibleContract);
    }

    // The interface a public class stands for, or none.
    static const InterfaceType* find(PyObject* type) {
        const auto file = Raised::require(PyObject_GetAttrString(type, "__module__"));
        const auto name = Raised::require(PyObject_GetAttrString(type, "__name__"));

        if (PyUnicode_Check(file.get()) == 0 || PyUnicode_Check(name.get()) == 0) {
            return nullptr;
        }

        const auto path = Raised::require(PyUnicode_FromFormat("%U.%U", file.get(), name.get()));
        const char* text = PyUnicode_AsUTF8(path.get());
        Raised::check(text != nullptr);
        const auto found = types().find(text);
        return found != types().end() && found->second->type() == type ? found->second : nullptr;
    }

    // The most derived interface that the class of an object has and the condition accepts, or none.
    template <typename Condition>
    static const InterfaceType* of(PyObject* object, Condition accepts) {
        PyObject* order = Py_TYPE(object)->tp_mro;

        for (Py_ssize_t index = 0; index < PyTuple_GET_SIZE(order); ++index) {
            const auto* found = find(PyTuple_GET_ITEM(order, index));

            if (found != nullptr && accepts(*found)) {
                return found;
            }
        }

        return nullptr;
    }

    // Whether an implementation in Python needs an event loop.
    bool loops() const noexcept { return storedLoops; }
    abi::ServiceKey key() const noexcept { return storedKey; }

    PyObject* type() const {
        if (storedType == nullptr) {
            Module::named(storedModule).load();
            const auto file = Raised::require(PyImport_ImportModule(storedFile));
            storedType = Raised::require(PyObject_GetAttrString(file.get(), storedName)).release();
        }

        return storedType;
    }

    // Takes a Python object as an owner of this interface: the native object behind a reference, or a new host for an implementation.
    detail::Owner lend(PyObject* object) const {
        const auto matches = PyObject_IsInstance(object, type());
        Raised::check(matches >= 0);

        if (matches == 0) {
            Raised::mismatch(storedName, object);
        }

        if (NativeObject::Type::describes(object)) {
            return detail::Owner::retain(NativeObject::value<detail::Owner>(object).token());
        }

        const auto* implemented = of(object, [&](const InterfaceType& found) { return found.storedHost != nullptr && found.depth(*this) >= 0; });

        if (implemented == nullptr) {
            PyErr_Format(PyExc_TypeError, "%s can only be implemented in another language", storedName);
            throw Raised();
        }

        return implemented->storedHost(object);
    }

    // The Python object of an owner: the implementation itself when it is written in Python, and a reference to it otherwise.
    Ref receive(detail::Owner owner) const {
        auto own = storedOwn(owner.token());
        return own ? std::move(own) : adopt(std::move(owner));
    }

    // Makes a reference to what an owner names, as the most derived interface its implementation has.
    Ref adopt(detail::Owner owner) const {
        Attachment::hold(owner.token());
        // The arguments of a call have no order, so the token is read before the owner moves.
        PyObject* reference = advertisedBy(owner.token()).proxy();
        return NativeObject::create(reference, std::move(owner));
    }

   private:
    static std::map<std::string, const InterfaceType*>& types() {
        static std::map<std::string, const InterfaceType*> stored;
        return stored;
    }

    const InterfaceType* base() const noexcept { return storedBase == nullptr ? nullptr : *storedBase; }

    // How many interfaces lie between this one and the given base, or a negative number when it is no base.
    int depth(const InterfaceType& ancestor) const noexcept {
        auto distance = 0;

        for (const auto* current = this; current != nullptr; current = current->base(), ++distance) {
            if (current == &ancestor) {
                return distance;
            }
        }

        return -1;
    }

    const InterfaceType& advertisedBy(abi::Token owner) const {
        const auto* result = this;
        auto deepest = 0;

        for (const auto& [name, candidate] : types()) {
            const auto distance = candidate->depth(*this);

            if (distance > deepest && polyglue_provider_supports(owner, candidate->storedKey.contract, candidate->storedKey.tableSize, nullptr) == Status::Ok) {
                result = candidate;
                deepest = distance;
            }
        }

        return *result;
    }

    // The class of the references Python holds: the public class with every method calling native code.
    PyObject* proxy() const {
        if (storedProxy == nullptr) {
            const auto members = Raised::require(PyDict_New());
            const auto file = Raised::require(PyUnicode_FromString(storedFile));
            Raised::check(PyDict_SetItemString(members.get(), "__module__", file.get()) == 0);

            for (auto& method : storedMethods) {
                const auto function = method.function();
                Raised::check(PyDict_SetItemString(members.get(), method.definition.ml_name, function.get()) == 0);
            }

            auto* native = base() == nullptr ? NativeObject::Type::get() : base()->proxy();
            storedProxy = Raised::require(PyObject_CallFunction(reinterpret_cast<PyObject*>(Py_TYPE(type())), "s(OO)O", storedName, native, type(), members.get())).release();
        }

        return storedProxy;
    }

    const std::string_view storedModule;
    const char* const storedFile;
    const char* const storedName;
    const abi::ServiceKey storedKey;
    const Host storedHost;
    const Own storedOwn;
    const bool storedLoops;
    const Link* const storedBase;
    const std::span<MethodEntry> storedMethods;
    mutable PyObject* storedType = nullptr;
    mutable PyObject* storedProxy = nullptr;
};

}  // namespace polyglue::python

#endif
