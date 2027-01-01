#ifndef POLYGLUE_BRIDGE_CALLBACK_CALL_HPP
#define POLYGLUE_BRIDGE_CALLBACK_CALL_HPP

#include <polyglue/abi.h>

#include <cstddef>
#include <functional>
#include <memory>
#include <polyglue/async-callback.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/bridge/callback-scope.hpp>
#include <polyglue/bridge/callback.hpp>
#include <polyglue/bridge/name.hpp>
#include <utility>

namespace polyglue::bridge {

template <Name Identity, typename Callback, std::size_t... Kept>
class CallbackCall;

// Calls the callback an owner names. A callback among its arguments ends with the call, except at the positions that may keep it.
template <Name Identity, typename R, typename... Arguments, std::size_t... Kept>
class CallbackCall<Identity, std::function<R(Arguments...)>, Kept...> {
   public:
    using Object = void;
    using Result = R;
    using Signature = R(Arguments...);
    static constexpr const char* name = Identity.text;

    static R call(abi::Token callback, Arguments... arguments) {
        // clang-format off
        return lend([&](auto&&... lent) { return Callback<std::function<Signature>>::invoke(callback, std::forward<decltype(lent)>(lent)...); }, std::index_sequence_for<Arguments...>(), std::move(arguments)...);
        // clang-format on
    }

    // The callback of another language, whose target reaches its function.
    template <typename Target>
    static std::function<Signature> wrap(Target target) {
        // clang-format off
        return [target = std::move(target)](Arguments... arguments) {
            return lend([&](const Arguments&... lent) { return target.call(name, lent...); }, std::index_sequence_for<Arguments...>(), std::move(arguments)...);
        };
        // clang-format on
    }

   private:
    static constexpr bool keeps(std::size_t position) noexcept { return ((position == Kept) || ...); }

    template <typename Function, std::size_t... Index>
    static R lend(const Function& function, std::index_sequence<Index...>, Arguments... arguments) {
        CallbackScope scope;
        return function(scope.template lendUnless<keeps(Index)>(std::move(arguments))...);
    }
};

template <Name Identity, typename R, typename... Arguments, std::size_t... Kept>
class CallbackCall<Identity, AsyncCallback<R(Arguments...)>, Kept...> {
   public:
    using Object = void;
    using Result = R;
    using Signature = R(Arguments...);
    static constexpr const char* name = Identity.text;

    static abi::Token start(abi::Token callback, Arguments... arguments) {
        // clang-format off
        return lend([&](auto scope, Arguments... lent) { return Callback<AsyncCallback<Signature>>::template start<R, Arguments...>(callback, name, std::move(scope), std::move(lent)...); }, std::index_sequence_for<Arguments...>(), std::move(arguments)...);
        // clang-format on
    }

    template <typename Target>
    static AsyncCallback<Signature> wrap(Target target) {
        // clang-format off
        return [target = std::move(target)](Arguments... arguments, Completion<R> completion) {
            lend([&](auto scope, const Arguments&... lent) { target.start(name, std::move(completion), std::move(scope), lent...); }, std::index_sequence_for<Arguments...>(), std::move(arguments)...);
        };
        // clang-format on
    }

   private:
    static constexpr bool keeps(std::size_t position) noexcept { return ((position == Kept) || ...); }

    template <typename Function, std::size_t... Index>
    static auto lend(const Function& function, std::index_sequence<Index...>, Arguments... arguments) {
        const auto scope = std::make_shared<CallbackScope>();
        return function(scope, scope->template lendUnless<keeps(Index)>(std::move(arguments))...);
    }
};

}  // namespace polyglue::bridge

#endif
