#ifndef POLYGLUE_PYTHON_INTERFACE_LINK_HPP
#define POLYGLUE_PYTHON_INTERFACE_LINK_HPP

#include <polyglue/python/interface-type.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>

namespace polyglue::python {

// Finds the entry of a C++ interface, which its generated file links while the app binary loads.
template <typename T>
class InterfaceLink {
   public:
    static const InterfaceType& get() {
        if (entry == nullptr) {
            throw RuntimeError(Status::IncompatibleContract);
        }

        return *entry;
    }

    static inline InterfaceType::Link entry = nullptr;
};

}  // namespace polyglue::python

#endif
