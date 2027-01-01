#pragma once

#import <Foundation/Foundation.h>
#include <polyglue/service.h>

#include <polyglue/owner.hpp>

namespace polyglue::objc {

// One interface of the app binary as the functions of the support see it, which take any interface.
class Binding {
   public:
    Binding(const Binding&) = delete;
    Binding& operator=(const Binding&) = delete;

    // The generated protocol, or the class of an interface that Objective-C only calls.
    virtual id type() const = 0;
    virtual abi::ServiceKey key() const noexcept = 0;

    // An owner of an object that Objective-C passes: the object behind a reference, or the implementation itself.
    virtual detail::Owner provide(id object) const = 0;

    // An object of Objective-C for the service, and for an owner.
    virtual id service() const = 0;
    virtual id open(abi::Token owner) const = 0;

    static const Binding& find(id type);

    // The first call through an empty slot creates the class that the IDL names, which this makes possible once for every service.
    static void bindCreator() noexcept;

   protected:
    Binding() noexcept;
    ~Binding() = default;

   private:
    static abi::Status POLYGLUE_CALL create(void*, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) noexcept;
    void create(NSString* name) const;

    static inline const Binding* first = nullptr;
    const Binding* const storedNext;
};

}  // namespace polyglue::objc
