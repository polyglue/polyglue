#pragma once

#import <Foundation/Foundation.h>

#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

namespace polyglue::objc {

// The parts of the type of a block.
template <typename T>
struct Block;

template <typename R, typename... T>
struct Block<R (^)(T...)> {
    using Type = R (^)(T...);

    // Calls a block of the app. A pointer or a block that differs only in the enum it names becomes the one of the declaration.
    template <typename... Values>
    static R call(Type block, const Values&... values) {
        return block(cast<T>(values)...);
    }

    // Makes a block that passes its arguments to a function.
    template <typename Function>
    static Type make(Function function) {
        // clang-format off
        return ^R(T... arguments) { return function(arguments...); };
        // clang-format on
    }

   private:
    template <typename Target, typename Value>
    static Target cast(const Value& value) {
        if constexpr (std::is_pointer_v<Target> && std::is_pointer_v<Value> && !std::is_convertible_v<Value, Target>) {
            return reinterpret_cast<Target>(value);
        } else if constexpr (std::is_convertible_v<Target, id> && std::is_convertible_v<Value, id>) {
            return static_cast<Target>(static_cast<id>(value));
        } else {
            return value;
        }
    }
};

}  // namespace polyglue::objc
