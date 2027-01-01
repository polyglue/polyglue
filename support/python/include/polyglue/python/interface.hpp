#ifndef POLYGLUE_PYTHON_INTERFACE_HPP
#define POLYGLUE_PYTHON_INTERFACE_HPP

#include <Python.h>

#include <array>
#include <memory>
#include <polyglue/bridge/interface.hpp>
#include <polyglue/object.hpp>
#include <polyglue/python/attachment.hpp>
#include <polyglue/python/host-calls.hpp>
#include <polyglue/python/interface-link.hpp>
#include <polyglue/python/interface-type.hpp>
#include <polyglue/python/loop.hpp>
#include <polyglue/python/method-entry.hpp>
#include <polyglue/python/method.hpp>
#include <polyglue/python/ref.hpp>
#include <string_view>
#include <type_traits>

// An interface can extend a deprecated one.
#include <polyglue/deprecated-begin.hpp>

namespace polyglue::python {

// Links one interface into the app binary: its methods and, when Python may implement it, the class that stands for a Python object.
template <typename T, typename Host, typename... Methods>
class Interface {
   public:
    Interface(std::string_view module, const char* file, const char* name) : storedType(module, file, name, detail::Object<T>::key(), host(), Interface::own, loops(), base(), entries) { InterfaceLink<T>::entry = &storedType; }

   private:
    static constexpr InterfaceType::Host host() noexcept {
        if constexpr (std::is_void_v<Host>) {
            return nullptr;
        } else {
            return Interface::implement;
        }
    }

    static constexpr bool loops() noexcept {
        if constexpr (std::is_void_v<Host>) {
            return false;
        } else {
            return Host::NeedsLoop::value;
        }
    }

    static constexpr const InterfaceType::Link* base() noexcept {
        if constexpr (std::is_void_v<typename bridge::Interface<T>::Base>) {
            return nullptr;
        } else {
            return &InterfaceLink<typename bridge::Interface<T>::Base>::entry;
        }
    }

    static detail::Owner implement(PyObject* object) {
        const auto loop = loops() ? Loop::of(object) : Loop::none();
        return detail::Object<T>::host(std::make_shared<Host>(object, loop.get()), Attachment::token());
    }

    static Ref own(abi::Token owner) {
        const auto implementation = detail::Object<T>::implementation(owner);
        const auto* written = dynamic_cast<const HostCalls*>(implementation.get());
        return written == nullptr ? Ref() : Ref::borrow(written->object());
    }

    static inline std::array<MethodEntry, sizeof...(Methods)> entries{Methods::entry()...};
    InterfaceType storedType;
};

}  // namespace polyglue::python

#include <polyglue/deprecated-end.hpp>

#endif
