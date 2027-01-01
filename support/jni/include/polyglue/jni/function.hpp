#ifndef POLYGLUE_JNI_FUNCTION_HPP
#define POLYGLUE_JNI_FUNCTION_HPP

#include <jni.h>

#include <concepts>
#include <cstddef>
#include <memory>
#include <polyglue/failure.hpp>
#include <polyglue/jni/convert.hpp>
#include <polyglue/jni/handle.hpp>
#include <polyglue/jni/native-function.hpp>
#include <polyglue/jni/native.hpp>
#include <polyglue/jni/operation.hpp>
#include <polyglue/jni/result-check.hpp>
#include <polyglue/owner.hpp>
#include <tuple>
#include <type_traits>
#include <utility>

namespace polyglue::jni {

template <typename Language, typename Method, typename Signature = typename Method::Signature>
class Function;

// The native function of a method. It reads the arguments, calls the method and writes its result.
template <typename Language, typename Method, typename R, typename... T>
class Function<Language, Method, R(T...)> {
   public:
    template <typename Item>
    struct ResultOf {
        using Type = typename Convert<Item, Language>::Direct;
    };

    template <typename Item>
        requires std::is_void_v<Item>
    struct ResultOf<Item> {
        using Type = void;
    };

    using Result = typename ResultOf<R>::Type;
    static constexpr bool isStatic = !requires { typename Method::Object; };

    static Result call(JNIEnv* env, jobject self, typename Convert<T, Language>::Direct... arguments) noexcept
        requires(!isStatic)
    {
        // clang-format off
        return NativeFunction::run(env, [&](Environment& scope) { return answer(scope, arguments..., token(scope, self)); }, Method::name);
        // clang-format on
    }

    static Result call(JNIEnv* env, typename Convert<T, Language>::Direct... arguments) noexcept
        requires isStatic
    {
        // clang-format off
        return NativeFunction::run(env, [&](Environment& scope) { return answer(scope, arguments...); }, Method::name);
        // clang-format on
    }

    // Starts an async method. Kotlin passes the continuation of the caller as its last argument.
    template <std::same_as<jobject>... Continuation>
    static jobject start(JNIEnv* env, jobject self, typename Convert<T, Language>::Direct... arguments, Continuation... continuation) noexcept
        requires(!isStatic)
    {
        // clang-format off
        return NativeFunction::run(env, [&](Environment& scope) {
            return wait(scope, [&] { return Method::start(token(scope, self), Convert<T, Language>::read(scope, arguments)...); }, continuation...);
        }, Method::name);
        // clang-format on
    }

    template <std::same_as<jobject>... Continuation>
    static jobject start(JNIEnv* env, typename Convert<T, Language>::Direct... arguments, Continuation... continuation) noexcept
        requires isStatic
    {
        // clang-format off
        return NativeFunction::run(env, [&](Environment& scope) { return wait(scope, [&] { return Method::start(Convert<T, Language>::read(scope, arguments)...); }, continuation...); }, Method::name);
        // clang-format on
    }

   private:
    static abi::Token token(const Environment& env, jobject self) { return Native::self<Handle<detail::Owner>>(env, self).token(); }

    template <typename Begin, typename... Continuation>
    static jobject wait(Environment& env, const Begin& begin, Continuation... continuation) {
        try {
            return Operation::await<Language>(env, std::make_unique<RunningOperation<Language, R, typename Method::Result>>(begin(), Method::name), continuation...);
        } catch (...) {
            // A suspended function throws. A future is how Java learns every failure, also of a call that never started.
            if constexpr (sizeof...(Continuation) != 0) {
                throw;
            } else {
                return Operation::refuse(env, detail::Failure::current(Method::name, "call"));
            }
        }
    }

    template <typename... Token>
    static Result answer(Environment& env, typename Convert<T, Language>::Direct... arguments, Token... owner) {
        // Braces read the arguments in order.
        std::tuple<decltype(Convert<T, Language>::read(env, arguments))...> values{Convert<T, Language>::read(env, arguments)...};
        // clang-format off
        const auto invoke = [&] {
            return std::apply([&](auto&... items) { return Method::call(owner..., std::move(items)...); }, values);
        };
        // clang-format on

        if constexpr (std::is_void_v<Result>) {
            lend(values, invoke);
        } else {
            Result result{};
            // clang-format off
            lend(values, [&] {
                auto value = invoke();
                result = ResultCheck::run([&] { return released(Convert<R, Language>::write(env, std::move(value))); });
            });
            // clang-format on
            return result;
        }
    }

    // Keeps the shared buffers among the arguments in place during the call.
    template <std::size_t Index = 0, typename Values, typename Call>
    static void lend(Values& values, const Call& call) {
        if constexpr (Index == sizeof...(T)) {
            call();
        } else if constexpr (requires { std::get<Index>(values).lend(call); }) {
            // clang-format off
            std::get<Index>(values).lend([&] { lend<Index + 1>(values, call); });
            // clang-format on
        } else {
            lend<Index + 1>(values, call);
        }
    }

    template <typename Written>
    static Result released(Written written) noexcept {
        if constexpr (std::is_same_v<Result, jobject>) {
            return written.release();
        } else {
            return written;
        }
    }
};

}  // namespace polyglue::jni

#endif
