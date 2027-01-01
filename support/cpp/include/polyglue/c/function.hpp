#ifndef POLYGLUE_C_FUNCTION_HPP
#define POLYGLUE_C_FUNCTION_HPP

#include <polyglue/abi.h>

#include <polyglue/c/answer.hpp>
#include <polyglue/c/convert.hpp>
#include <polyglue/c/value-type.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/limits.hpp>
#include <type_traits>

namespace polyglue::c {

template <typename Method, typename Signature = typename Method::Signature>
class Function;

// The C function of a method. It reads the arguments, calls the method and writes its result.
template <typename Method, typename R, typename... Arguments>
class Function<Method, R(Arguments...)> {
   public:
    // A method of an object.
    static polyglue_status call(Answer<R> answer, abi::Token self, const View<Arguments>&... arguments)
        requires requires { typename Method::Object; }
    {
        // clang-format off
        return run(answer, [&]([[maybe_unused]] Limits& limits) { return Method::call(self, Convert<Arguments>::read(arguments, limits)...); });
        // clang-format on
    }

    static polyglue_status call(Answer<R> answer, const View<Arguments>&... arguments)
        requires(!requires { typename Method::Object; })
    {
        // clang-format off
        return run(answer, [&]([[maybe_unused]] Limits& limits) { return Method::call(Convert<Arguments>::read(arguments, limits)...); });
        // clang-format on
    }

    // An async method of an object.
    static polyglue_status start(Started started, abi::Token self, const View<Arguments>&... arguments)
        requires requires { typename Method::Object; }
    {
        // clang-format off
        return launch(started, [&]([[maybe_unused]] Limits& limits) { return Method::start(self, Convert<Arguments>::read(arguments, limits)...); });
        // clang-format on
    }

    static polyglue_status start(Started started, const View<Arguments>&... arguments)
        requires(!requires { typename Method::Object; })
    {
        // clang-format off
        return launch(started, [&]([[maybe_unused]] Limits& limits) { return Method::start(Convert<Arguments>::read(arguments, limits)...); });
        // clang-format on
    }

   private:
    template <typename Call>
    static polyglue_status run(const Answer<R>& answer, Call call) noexcept {
        // clang-format off
        return guard(answer.details, [&](Limits& limits) {
            answer.require();

            if constexpr (std::is_void_v<R>) {
                call(limits);
            } else {
                answer.write(call(limits));
            }
        });
        // clang-format on
    }

    template <typename Call>
    static polyglue_status launch(const Started& started, Call call) noexcept {
        // clang-format off
        return guard(started.details, [&](Limits& limits) {
            Check::empty(started.operation);
            const auto operation = call(limits);
            *started.operation = operation;
            ValueType<R>::bindReader(operation);
        });
        // clang-format on
    }

    template <typename Call>
    static polyglue_status guard(polyglue_error_details** details, Call call) noexcept {
        if (details != nullptr) {
            *details = nullptr;
        }

        try {
            Limits limits;
            call(limits);
            return Status::Ok;
        } catch (...) {
            return detail::Failure::publish(details, detail::Failure::current(Method::name, "call"));
        }
    }
};

}  // namespace polyglue::c

#endif
