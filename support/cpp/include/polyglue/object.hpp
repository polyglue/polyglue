#ifndef POLYGLUE_OBJECT_HPP
#define POLYGLUE_OBJECT_HPP

#include <polyglue/service.h>

#include <memory>
#include <polyglue/owner.hpp>

namespace polyglue::detail {

// The conversions between an interface and the runtime. The generated bridge of the interface instantiates them.
template <typename T>
class Object {
   public:
    // The object an owner names: the implementation itself when it is written in C++, and a proxy otherwise.
    static std::shared_ptr<T> open(abi::Token owner);

    // The implementation behind an owner, whichever language it is written in, so a language recognizes an object of its own.
    static std::shared_ptr<T> implementation(abi::Token owner);

    // An owner of the object. An implementation written in C++ belongs to the attachment of C++.
    static Owner bind(const std::shared_ptr<T>& object);

    // The object an implementation of another language stands for, which belongs to the attachment of that language.
    static Owner host(std::shared_ptr<T> implementation, abi::Token attachment);

    // A reference that a language keeps, with every interface its object has. Its calls enter the runtime and fail once the attachment of that language closes.
    static std::shared_ptr<T> reference(Owner owner, abi::Token attachment);

    // A reference to the service of the interface, which a language keeps too.
    static std::shared_ptr<T> service(abi::Token attachment);

    static abi::ServiceKey key() noexcept;

   private:
    // Adds the interface to the ones that extend its base while the program loads.
    static const bool derives;
};

}  // namespace polyglue::detail

#endif
