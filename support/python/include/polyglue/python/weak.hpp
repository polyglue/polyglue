#ifndef POLYGLUE_PYTHON_WEAK_HPP
#define POLYGLUE_PYTHON_WEAK_HPP

#include <polyglue/owner.hpp>
#include <polyglue/python/interface-type.hpp>

namespace polyglue::python {

// The native value of a weak reference and the interface it locks to.
struct Weak {
    detail::WeakOwner owner;
    const InterfaceType* interface;
};

}  // namespace polyglue::python

#endif
