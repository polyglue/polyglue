#ifndef POLYGLUE_C_OUTCALL_HPP
#define POLYGLUE_C_OUTCALL_HPP

#include <polyglue/bridge.h>

#include <memory>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/bridge/callback-scope.hpp>
#include <polyglue/c/convert.hpp>
#include <polyglue/c/memory.hpp>
#include <polyglue/c/value-type.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <tuple>
#include <type_traits>
#include <utility>

namespace polyglue::c {

template <typename Signature>
class Outcall;

// A call from C++ to a function the app wrote in C, which submits its result or finishes the completion.
template <typename R, typename... Arguments>
class Outcall<R(Arguments...)> {
   public:
    template <typename Call>
    static R call(const char* operation, Call call, const Arguments&... arguments) {
        Memory memory;
        abi::ErrorDetails* details = nullptr;

        if constexpr (std::is_void_v<R>) {
            const auto status = call(Convert<Arguments>::view(arguments, memory)..., &details);
            require(operation, status, details);
        } else {
            abi::Reply reply{&ValueType<R>::value, {}};
            const auto status = call(Convert<Arguments>::view(arguments, memory)..., &reply, &details);
            const std::unique_ptr<void, abi::Destroy> result(reply.value.data, reply.value.destroy);
            require(operation, status, details);

            if (!result) {
                throw detail::Failure::make(Status::InvalidDescriptor, operation, "provider", "The function returned without a result");
            }

            return std::move(*static_cast<R*>(result.get()));
        }
    }

    // The function borrows the arguments until it ends the call, so the call keeps them with the callbacks its caller lends.
    template <typename Call>
    static void start(const char* operation, Call call, Completion<R> completion, std::shared_ptr<const bridge::CallbackScope> scope, const Arguments&... arguments) {
        const auto token = detail::AsyncAbi::token(completion);
        ValueType<R>::bindWriter(token.completion);
        const auto* const kept = keep(token.execution, std::move(scope), arguments...);
        abi::ErrorDetails* details = nullptr;
        // clang-format off
        const auto status = std::apply([&](const auto&... views) { return call(views..., token, &details); }, kept->views);
        // clang-format on
        require(operation, status, details);

        // The function that accepts the call finishes it.
        (void)detail::AsyncAbi::release(completion);
    }

   private:
    struct Kept {
        explicit Kept(std::shared_ptr<const bridge::CallbackScope> lent, const Arguments&... arguments) : scope(std::move(lent)), values(arguments...) {
            // clang-format off
            std::apply([this](const auto&... borrowed) { views = {Convert<Arguments>::view(borrowed, memory)...}; }, values);
            // clang-format on
        }

        static void POLYGLUE_CALL destroy(void* kept) noexcept { const std::unique_ptr<Kept> owned(static_cast<Kept*>(kept)); }

        const std::shared_ptr<const bridge::CallbackScope> scope;
        const std::tuple<Arguments...> values;
        Memory memory;
        std::tuple<typename Convert<Arguments>::View...> views;
    };

    static const Kept* keep(abi::Token execution, std::shared_ptr<const bridge::CallbackScope> scope, const Arguments&... arguments) {
        auto kept = std::make_unique<Kept>(std::move(scope), arguments...);
        abi::Payload payload{kept.get(), Kept::destroy, sizeof(Kept)};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_async_execution_keep(execution, &payload, runtime.details()));
        return kept.release();
    }

    static void require(const char* operation, abi::Status status, abi::ErrorDetails* details) {
        if (status != Status::Ok) {
            throw detail::Failure::adopt(status, details, operation);
        }

        polyglue_error_details_destroy(details);
    }
};

}  // namespace polyglue::c

#endif
