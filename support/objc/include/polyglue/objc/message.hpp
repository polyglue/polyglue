#pragma once

#import <Foundation/Foundation.h>
#import <objc/message.h>

#include <polyglue/objc/invocation.hpp>
#include <type_traits>

namespace polyglue::objc {

// Sends one message with the types of a method.
template <typename R, typename... T>
class Message {
   public:
    Message(id object, SEL selector) noexcept : storedObject(object), storedSelector(selector) {}

    R operator()(T... arguments) const {
        return reinterpret_cast<R (*)(id, SEL, T...)>(objc_msgSend)(storedObject, storedSelector, arguments...);
    }

   private:
    __unsafe_unretained const id storedObject;
    const SEL storedSelector;
};

template <typename Signature>
struct MessageType;

template <typename R, typename... T>
struct MessageType<R(T...)> {
    template <typename Item>
    static auto call() {
        if constexpr (std::is_void_v<Item>) {
            return std::type_identity<Message<BOOL, typename Convert<T>::Type..., NSError * __autoreleasing*>>();
        } else if constexpr (Returned<Item>::value) {
            return std::type_identity<Message<typename Convert<Item>::Type, typename Convert<T>::Type..., NSError * __autoreleasing*>>();
        } else {
            return std::type_identity<Message<BOOL, typename Convert<T>::Type..., void*, NSError * __autoreleasing*>>();
        }
    }

    using Call = typename decltype(call<R>())::type;
    using Start = Message<void, typename Convert<T>::Type..., id>;
};

}  // namespace polyglue::objc
