#ifndef POLYGLUE_C_TABLE_HPP
#define POLYGLUE_C_TABLE_HPP

#include <polyglue/value.h>

#include <polyglue/c/host-calls.hpp>

namespace polyglue::c {

// The base of the generated class that stands for an object of the app written in C. It declares nothing but its constructor, because a name of its own would hide a method of the IDL.
template <typename T, typename Functions>
class Table : public T, public HostCalls<Functions> {
   public:
    Table(const Functions& functions, void* cookie, polyglue_destroy destroy) noexcept : HostCalls<Functions>(functions, cookie, destroy) {}
};

}  // namespace polyglue::c

#endif
