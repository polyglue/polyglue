#pragma once

#import <Foundation/Foundation.h>

#include <polyglue/objc/invocation.hpp>
#include <polyglue/objc/object-reference.hpp>
#include <polyglue/objc/operation.hpp>
#include <tuple>
#include <type_traits>
#include <utility>

namespace polyglue::objc {

template <typename Method, typename Signature = typename Method::Signature>
class Function;

// The body of a method of Objective-C. It reads the arguments, calls the method of the IDL and writes its result.
//
// The arguments of the method come first, then the pointers of the result and the error, or the completion block of an async method. A static method has no owner.
template <typename Method, typename R, typename... T>
class Function<Method, R(T...)> {
   public:
    static auto call(id<PolyGlueObject> self, typename Convert<T>::Type... arguments, auto... outputs) { return call(self.token, arguments..., outputs...); }

    static auto call(abi::Token owner, typename Convert<T>::Type... arguments, auto... outputs) {
        // clang-format off
        return answer([&](auto &...values) { return Method::call(owner, std::move(values)...); }, arguments..., outputs...);
        // clang-format on
    }

    static auto call(typename Convert<T>::Type... arguments, auto... outputs)
        requires(!requires { typename Method::Object; })
    {
        // clang-format off
        return answer([&](auto &...values) { return Method::call(std::move(values)...); }, arguments..., outputs...);
        // clang-format on
    }

    // Starts an async method and returns what cancels it.
    static PolyGlueAsyncCall* start(id<PolyGlueObject> self, typename Convert<T>::Type... arguments, auto completion) { return start(self.token, arguments..., completion); }

    static PolyGlueAsyncCall* start(abi::Token owner, typename Convert<T>::Type... arguments, auto completion) {
        // clang-format off
        return begin([&](auto &...values) { return Method::start(owner, std::move(values)...); }, arguments..., completion);
        // clang-format on
    }

    static PolyGlueAsyncCall* start(typename Convert<T>::Type... arguments, auto completion)
        requires(!requires { typename Method::Object; })
    {
        // clang-format off
        return begin([&](auto &...values) { return Method::start(std::move(values)...); }, arguments..., completion);
        // clang-format on
    }

   private:
    // Braces read the arguments in order.
    template <typename Call>
    static auto apply(const Call& call, typename Convert<T>::Type... arguments) {
        [[maybe_unused]] Limits limits;
        std::tuple<decltype(Convert<T>::read(arguments, limits))...> values{Convert<T>::read(arguments, limits)...};
        return std::apply(call, values);
    }

    template <typename Call>
    static BOOL answer(const Call& invoke, typename Convert<T>::Type... arguments, NSError * __autoreleasing * error)
        requires std::is_void_v<R>
    {
        // clang-format off
        return Failures::run(Method::name, error, [&] { apply(invoke, arguments...); });
        // clang-format on
    }

    template <typename Call>
    static auto answer(const Call& invoke, typename Convert<T>::Type... arguments, NSError * __autoreleasing * error)
        requires Returned<R>::value
    {
        typename Convert<R>::Type result = nil;
        // clang-format off
        Failures::run(Method::name, error, [&] { result = written(apply(invoke, arguments...)); });
        // clang-format on
        return result;
    }

    template <typename Call, typename Output>
    static BOOL answer(const Call& invoke, typename Convert<T>::Type... arguments, Output* result, NSError * __autoreleasing * error) {
        // clang-format off
        return Failures::run(Method::name, error, [&] {
            if (result == nullptr) {
                Failures::refuse("The pointer of the result is NULL");
            }

            *result = written(apply(invoke, arguments...));
        });
        // clang-format on
    }

    static auto written(auto value) {
        // clang-format off
        return Failures::result([&] {
            Limits limits;
            return Convert<R>::write(std::move(value), limits);
        });
        // clang-format on
    }

    template <typename Call, typename Completion>
    static PolyGlueAsyncCall* begin(const Call& start, typename Convert<T>::Type... arguments, Completion completion) {
        // clang-format off
        return Operation<R, typename Method::Result>::run(Method::name, completion, [&] { return apply(start, arguments...); });
        // clang-format on
    }
};

}  // namespace polyglue::objc
