#ifndef POLYGLUE_WIRE_FUNCTION_HPP
#define POLYGLUE_WIRE_FUNCTION_HPP

#include <polyglue/wire.h>

#include <polyglue/failure.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/wire/convert.hpp>
#include <polyglue/wire/reader.hpp>
#include <polyglue/wire/value-type.hpp>
#include <type_traits>
#include <utility>

namespace polyglue::wire {

template <typename Method, typename Signature = typename Method::Signature>
class Function;

// The exported function of a method. It reads the arguments, calls the method and writes its result.
template <typename Method, typename R, typename... Arguments>
class Function<Method, R(Arguments...)> {
   public:
    static abi::Status call(abi::WireCall* request) noexcept {
        // clang-format off
        return guard(*request, [&](auto&&... arguments) {
            if constexpr (std::is_void_v<R>) {
                Method::call(std::move(arguments)...);
            } else {
                answer(*request, Method::call(std::move(arguments)...));
            }
        });
        // clang-format on
    }

    // Starts an async method and writes its operation, whose result polyglue_async_take gives as bytes.
    static abi::Status start(abi::WireCall* request) noexcept {
        // clang-format off
        return guard(*request, [&](auto&&... arguments) {
            request->owner = Method::start(std::move(arguments)...);
            ValueType<R>::bindReader(request->owner);
        });
        // clang-format on
    }

   private:
    // Runs a call once its block has nothing left to read. The arguments live until it returns.
    struct Run {
        template <typename Call, typename... Values>
        Run(const Reader& reader, const Call& call, Values&&... values) {
            reader.finish();
            call(std::forward<Values>(values)...);
        }
    };

    template <typename Call>
    static abi::Status guard(abi::WireCall& request, Call call) noexcept {
        request.result = {};
        request.owner = {};
        request.details = nullptr;

        try {
            Reader reader(request.arguments);
            // Braces read the arguments in order.
            // clang-format off
            Run{reader, [&](auto&&... values) {
                if constexpr (requires { typename Method::Object; }) {
                    call(abi::Token(request.self), std::move(values)...);
                } else {
                    call(std::move(values)...);
                }
            }, Convert<Arguments>::read(reader)...};
            // clang-format on
            return Status::Ok;
        } catch (...) {
            return detail::Failure::publish(&request.details, detail::Failure::current(Method::name, "call"));
        }
    }

    template <typename Value>
    static void answer(abi::WireCall& request, Value value) {
        abi::Payload memory{};
        abi::ErrorDetails* details = nullptr;
        const auto status = ValueType<Value>::write(&value, &request.result, &memory, &details);

        if (status != Status::Ok) {
            throw detail::Failure::adopt(status, details);
        }

        detail::RuntimeCall runtime;
        const auto adopted = polyglue_value_adopt(detail::Runtime::context(), &memory, &request.owner, runtime.details());

        if (adopted != Status::Ok) {
            memory.destroy(memory.data);
            request.result = {};
            runtime.require(adopted);
        }
    }
};

}  // namespace polyglue::wire

#endif
