#ifndef POLYGLUE_PYTHON_WEAK_FUNCTIONS_HPP
#define POLYGLUE_PYTHON_WEAK_FUNCTIONS_HPP

#include <Python.h>
#include <polyglue/abi.h>

#include <array>
#include <cstdint>
#include <memory>
#include <polyglue/owner.hpp>
#include <polyglue/python/attachment.hpp>
#include <polyglue/python/guard.hpp>
#include <polyglue/python/handle.hpp>
#include <polyglue/python/interface-type.hpp>
#include <polyglue/python/native-object.hpp>
#include <polyglue/python/ref.hpp>
#include <polyglue/python/weak.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <utility>

namespace polyglue::python {

// The functions of PolyGlueWeakRef.
class WeakFunctions {
   public:
    static constexpr std::array<PyMethodDef, 2> all() noexcept { return {{{"weak_create", WeakFunctions::create, METH_O, nullptr}, {"weak_lock", WeakFunctions::lock, METH_O, nullptr}}}; }

   private:
    static PyObject* create(PyObject*, PyObject* object) noexcept {
        // clang-format off
        return Guard::run("PolyGlueWeakRef", [&] {
            const auto* interface = NativeObject::Type::describes(object) ? InterfaceType::of(object, [](const InterfaceType&) { return true; }) : nullptr;

            if (interface == nullptr) {
                throw RuntimeError(Status::InvalidArgument);
            }

            abi::Token weak{};
            detail::RuntimeCall runtime;
            runtime.require(polyglue_provider_weaken(NativeObject::value<detail::Owner>(object).token(), &weak, runtime.details()));
            detail::WeakOwner owner(weak);
            Attachment::hold(weak);
            return Handle<Weak>::create(std::make_unique<Weak>(Weak{std::move(owner), interface}));
        });
        // clang-format on
    }

    static PyObject* lock(PyObject*, PyObject* reference) noexcept {
        // clang-format off
        return Guard::run("PolyGlueWeakRef.lock", [&] {
            const auto& weak = NativeObject::value<Weak>(reference);
            abi::Token owner{};
            std::uint32_t present = 0;
            detail::RuntimeCall runtime;
            runtime.require(polyglue_weak_upgrade(weak.owner.token(), &owner, &present, runtime.details()));
            return present == 0 ? Ref::borrow(Py_None) : weak.interface->receive(detail::Owner(owner));
        });
        // clang-format on
    }
};

}  // namespace polyglue::python

#endif
