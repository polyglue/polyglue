#pragma once

#import <Foundation/Foundation.h>

#include <memory>
#include <polyglue/async-completion.hpp>
#include <polyglue/objc/answer.hpp>
#include <polyglue/objc/convert-containers.hpp>
#include <polyglue/objc/convert.hpp>
#include <tuple>
#include <type_traits>
#include <utility>

namespace polyglue::objc {

template <typename T>
struct IsOptional : std::false_type {};

template <typename T>
struct IsOptional<std::optional<T>> : std::true_type {};

// Whether a method returns its result, which is nil when it fails. Any other result is written through a pointer.
template <typename R>
struct Returned : std::bool_constant<ObjectType<typename Convert<R>::Type> && !IsOptional<R>::value> {};

template <>
struct Returned<void> : std::false_type {};

template <typename Signature>
class Invocation;

// Calls a method or a block of Objective-C with the values of C++. The target takes the converted arguments, then the pointers of the result and the error, or the completion block of an async call.
template <typename R, typename... T>
class Invocation<R(T...)> {
   public:
    template <typename Target, typename... Values>
    static auto call(const char* name, const Target& target, const Values&... values) {
        @autoreleasepool {
            try {
                Limits limits;
                // Braces write the arguments in order.
                const std::tuple<decltype(Convert<T>::write(values, limits))...> arguments{Convert<T>::write(values, limits)...};
                // clang-format off
                return std::apply([&](const auto &...converted) {
                    const auto finish = [&] { (finished(converted), ...); };
                    return answered(name, finish, [&](auto... outputs) { return target(converted..., outputs...); });
                }, arguments);
                // clang-format on
            } catch (...) {
                throw Failures::current(name, "provider");
            }
        }
    }

    template <typename Target, typename Result, typename... Values>
    static void start(const char* name, const Target& target, Completion<Result> completion, std::shared_ptr<const void> scope, const Values&... values) {
        @autoreleasepool {
            try {
                Limits limits;
                const std::tuple<decltype(Convert<T>::write(values, limits))...> arguments{Convert<T>::write(values, limits)...};
                const auto answer = std::make_shared<Answer<R, Result>>(std::move(completion), name, std::move(scope));

                // An exception of the app can leave its reference to the block behind, so the answer fails here.
                try {
                    // clang-format off
                    std::apply([&](const auto &...converted) { target(converted..., Answer<R, Result>::block(answer)); }, arguments);
                    // clang-format on
                } catch (...) {
                    answer->fail();
                }
            } catch (...) {
                throw Failures::current(name, "provider");
            }
        }
    }

   private:
    template <typename Finish, typename Call>
    static auto answered(const char* name, const Finish& finish, const Call& call) {
        NSError* __autoreleasing error = nil;

        if constexpr (std::is_void_v<R>) {
            require(call(&error), error, name);
            finish();
        } else if constexpr (Returned<R>::value) {
            const typename Convert<R>::Type result = call(&error);

            require(result != nil, error, name);
            finish();
            return read(result);
        } else {
            // An object in this place belongs to the pool, like an error, and the message passes the pointer without its type.
            if constexpr (ObjectType<typename Convert<R>::Type>) {
                __autoreleasing id result = nil;
                require(call(reinterpret_cast<void*>(&result), &error), error, name);
                finish();
                return read(result);
            } else {
                typename Convert<R>::Type result{};
                require(call(static_cast<void*>(&result), &error), error, name);
                finish();
                return read(result);
            }
        }
    }

    static void require(BOOL succeeded, NSError* error, const char* name) {
        if (!succeeded) {
            throw Failures::provider(error, name);
        }
    }

    static auto read(typename Convert<std::conditional_t<std::is_void_v<R>, int, R>>::Type value) {
        Limits limits;
        // clang-format off
        return Failures::result([&] { return Convert<R>::read(value, limits); });
        // clang-format on
    }

    template <typename Written>
    static void finished(const Written& written) {
        if constexpr (requires { written.finish(); }) {
            written.finish();
        }
    }
};

}  // namespace polyglue::objc
