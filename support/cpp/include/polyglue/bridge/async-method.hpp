#ifndef POLYGLUE_BRIDGE_ASYNC_METHOD_HPP
#define POLYGLUE_BRIDGE_ASYNC_METHOD_HPP

#include <polyglue/abi.h>

#include <cstddef>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/async-future.hpp>
#include <polyglue/bridge/callback-scope.hpp>
#include <polyglue/bridge/interface-table.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/provider-proxy.hpp>
#include <tuple>
#include <utility>

namespace polyglue::bridge {

template <typename T, typename Signature>
struct AsyncFunction;

template <typename T, typename R, typename... Arguments>
struct AsyncFunction<T, R(Arguments...)> {
    using Type = void (T::*)(Arguments..., Completion<R>);
};

template <typename R, typename... Arguments>
struct AsyncFunction<void, R(Arguments...)> {
    using Type = void (*)(Arguments..., Completion<R>);
};

template <Name Identity, typename T, typename Type, typename AsyncFunction<T, Type>::Type Function, std::size_t... Kept>
class AsyncMethod;

// An async method of an interface: its name in the IDL, its signature, the function that implements it and the positions of the callbacks the implementation may keep.
template <Name Identity, typename T, typename R, typename... Arguments, typename AsyncFunction<T, R(Arguments...)>::Type Function, std::size_t... Kept>
class AsyncMethod<Identity, T, R(Arguments...), Function, Kept...> {
   public:
    using Object = T;
    using Result = R;
    using Signature = R(Arguments...);
    static constexpr const char* name = Identity.text;

    // Starts the call on the implementation behind an owner, which stays in place until the work ends.
    static abi::Token start(abi::Token owner, Arguments... arguments) {
        try {
            // clang-format off
            return detail::AsyncAbi::start<R>(owner, Interface<T>::contract.id, sizeof(InterfaceTable<T>), name, [arguments = std::tuple<Arguments...>(std::move(arguments)...), scope = CallbackScope()](const abi::AsyncInvocation& invocation, Completion<R> completion) mutable {
                const auto object = reinterpret_cast<const InterfaceTable<T>*>(invocation.table)->open(invocation.cookie);
                run(*object, arguments, scope, std::move(completion), std::index_sequence_for<Arguments...>());
            });
            // clang-format on
        } catch (...) {
            throw detail::Failure::current(name, "provider");
        }
    }

    // The future of a call on an object of this program or on a proxy.
    static Future<R> call(T& object, Arguments... arguments) {
        if (const auto* proxy = dynamic_cast<const detail::ProviderProxy*>(&object)) {
            return detail::AsyncAbi::future<R>(start(proxy->token(), std::move(arguments)...));
        }

        // clang-format off
        return detail::AsyncAbi::run<R>(name, [&object, arguments = std::tuple<Arguments...>(std::move(arguments)...)](Completion<R> completion) mutable {
            std::apply([&](Arguments&... values) { (object.*Function)(std::move(values)..., std::move(completion)); }, arguments);
        });
        // clang-format on
    }

   private:
    static constexpr bool keeps(std::size_t position) noexcept { return ((position == Kept) || ...); }

    template <std::size_t... Index>
    static void run(T& object, std::tuple<Arguments...>& arguments, CallbackScope& scope, Completion<R> completion, std::index_sequence<Index...>) {
        (object.*Function)(scope.template lendUnless<keeps(Index)>(std::move(std::get<Index>(arguments)))..., std::move(completion));
    }
};

// An async static method.
template <Name Identity, typename R, typename... Arguments, typename AsyncFunction<void, R(Arguments...)>::Type Function, std::size_t... Kept>
class AsyncMethod<Identity, void, R(Arguments...), Function, Kept...> {
   public:
    using Result = R;
    using Signature = R(Arguments...);
    static constexpr const char* name = Identity.text;

    static abi::Token start(Arguments... arguments) {
        try {
            // clang-format off
            return detail::AsyncAbi::start<R>(detail::LocalProvider::owner(), detail::LocalProvider::contract, sizeof(abi::AbiHeader), name, [arguments = std::tuple<Arguments...>(std::move(arguments)...), scope = CallbackScope()](const abi::AsyncInvocation&, Completion<R> completion) mutable {
                run(arguments, scope, std::move(completion), std::index_sequence_for<Arguments...>());
            });
            // clang-format on
        } catch (...) {
            throw detail::Failure::current(name, "provider");
        }
    }

    static Future<R> call(Arguments... arguments) { return detail::AsyncAbi::future<R>(start(std::move(arguments)...)); }

   private:
    static constexpr bool keeps(std::size_t position) noexcept { return ((position == Kept) || ...); }

    template <std::size_t... Index>
    static void run(std::tuple<Arguments...>& arguments, CallbackScope& scope, Completion<R> completion, std::index_sequence<Index...>) {
        Function(scope.template lendUnless<keeps(Index)>(std::move(std::get<Index>(arguments)))..., std::move(completion));
    }
};

template <Name Identity, typename Signature, typename AsyncFunction<void, Signature>::Type Function, std::size_t... Kept>
using AsyncStaticMethod = AsyncMethod<Identity, void, Signature, Function, Kept...>;

}  // namespace polyglue::bridge

#endif
