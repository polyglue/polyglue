#pragma once

#import <Foundation/Foundation.h>

#include <cstddef>
#include <functional>
#include <memory>
#include <polyglue/async-callback.hpp>
#include <polyglue/bridge/callback-call.hpp>
#include <polyglue/bridge/callback.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/objc/attachment.hpp>
#include <polyglue/objc/block.hpp>
#include <polyglue/objc/function.hpp>
#include <polyglue/objc/invocation.hpp>
#include <polyglue/owner.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::objc {

// What Objective-C knows of a callback of the IDL: its name there, its C++ type, the type of its blocks and the positions of the callbacks that it may keep. Generated code derives from it, because two callbacks can have one C++ type.
template <bridge::Name Identity, typename Function, typename Type, std::size_t... Kept>
struct Callback {
    using Value = Function;
    using Block = Type;
    using Call = bridge::CallbackCall<Identity, Function, Kept...>;
    using Signature = typename Call::Signature;
};

// The block of the app behind a callback, which the copies of the callback share.
template <typename Type, typename Signature>
class Target {
   public:
    explicit Target(Type block) : storedBlock([block copy]) {}

    template <typename... Values>
    auto call(const char* name, const Values&... values) const {
        // clang-format off
        return Invocation<Signature>::call(name, [&](const auto &...arguments) { return Block<Type>::call(storedBlock, arguments...); }, values...);
        // clang-format on
    }

    template <typename Completion, typename Scope, typename... Values>
    void start(const char* name, Completion completion, Scope scope, const Values&... values) const {
        // clang-format off
        Invocation<Signature>::start(name, [&](const auto &...arguments) { Block<Type>::call(storedBlock, arguments...); }, std::move(completion), std::move(scope), values...);
        // clang-format on
    }

   private:
    const Type storedBlock;
};

// Converts a callback, whose generated type is T.
template <typename T>
    requires requires { typename T::Call::Signature; }
struct Convert<T> : ConvertObject<Convert<T>, typename T::Block> {
    using Value = typename T::Value;
    using Callbacks = bridge::Callback<Value>;

    static Value read(id value, Limits&) {
        if (value == nil) {
            Failures::refuse("A block is nil");
        }

        const auto owner = Callbacks::host(T::Call::wrap(Target<typename T::Block, typename T::Signature>(value)), Attachment::token());
        return Callbacks::open(owner.token());
    }

    static typename T::Block write(const Value& value, Limits&) {
        const auto owner = std::make_shared<const detail::Owner>(Callbacks::bind(value));
        Attachment::hold(owner->token());

        // clang-format off
        return Block<typename T::Block>::make([owner](auto... arguments) {
            if constexpr (requires { T::Call::start; }) {
                Function<typename T::Call, typename T::Signature>::start(owner->token(), arguments...);
            } else {
                return Function<typename T::Call, typename T::Signature>::call(owner->token(), arguments...);
            }
        });
        // clang-format on
    }
};

}  // namespace polyglue::objc
