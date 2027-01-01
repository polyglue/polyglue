#pragma once

#import <Foundation/Foundation.h>

#include <polyglue/async-completion.hpp>
#include <polyglue/host-object.hpp>
#include <polyglue/objc/invocation.hpp>
#include <polyglue/objc/message.hpp>
#include <utility>

namespace polyglue::objc {

// An object of Objective-C that implements an interface, whichever interface it stands for, so Objective-C gets its own object back. It stands beside the interface of the app and never derives from it, so its names meet no method of the IDL.
class HostCalls : public detail::HostObject {
   public:
    explicit HostCalls(id object) noexcept : storedObject(object) {}

    // Releasing the object can run code of the app on a thread without a pool.
    ~HostCalls() override {
        @autoreleasepool {
            storedObject = nil;
        }
    }

    id object() const noexcept { return storedObject; }

    template <typename Method, typename Signature = typename Method::Signature, typename... Values>
    typename Method::Result call(SEL selector, const Values&... values) const {
        return Invocation<Signature>::call(Method::name, typename MessageType<Signature>::Call(storedObject, selector), values...);
    }

    template <typename Method, typename Signature = typename Method::Signature, typename... Values>
    void start(SEL selector, Completion<typename Method::Result> completion, const Values&... values) const {
        Invocation<Signature>::start(Method::name, typename MessageType<Signature>::Start(storedObject, selector), std::move(completion), nullptr, values...);
    }

   private:
    id storedObject;
};

}  // namespace polyglue::objc
