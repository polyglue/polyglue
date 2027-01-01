#ifndef POLYGLUE_BRIDGE_METHOD_HPP
#define POLYGLUE_BRIDGE_METHOD_HPP

#include <polyglue/abi.h>

#include <cstddef>
#include <polyglue/bridge/callback-scope.hpp>
#include <polyglue/bridge/interface-table.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/bridge/pin.hpp>
#include <polyglue/failure.hpp>
#include <utility>

namespace polyglue::bridge {

template <Name Identity, auto Function, typename Type, std::size_t... Kept>
class MethodCall;

// A synchronous method of an interface: its name in the IDL, its function and the positions of the callbacks its implementation may keep.
template <Name Identity, auto Function, std::size_t... Kept>
using Method = MethodCall<Identity, Function, decltype(Function), Kept...>;

template <Name Identity, auto Function, typename T, typename R, typename... Arguments, std::size_t... Kept>
class MethodCall<Identity, Function, R (T::*)(Arguments...), Kept...> {
   public:
    using Object = T;
    using Result = R;
    using Signature = R(Arguments...);
    static constexpr const char* name = Identity.text;

    // Calls the implementation behind an owner, whichever language it is written in.
    static R call(abi::Token owner, Arguments... arguments) {
        return run(owner, std::index_sequence_for<Arguments...>(), std::move(arguments)...);
    }

   private:
    static constexpr bool keeps(std::size_t position) noexcept { return ((position == Kept) || ...); }

    template <std::size_t... Index>
    static R run(abi::Token owner, std::index_sequence<Index...>, Arguments... arguments) {
        try {
            const Pin<InterfaceTable<T>> pin(owner, Interface<T>::contract.id);
            const auto object = pin.table().open(pin.cookie());
            CallbackScope scope;
            return ((*object).*Function)(scope.template lendUnless<keeps(Index)>(std::move(arguments))...);
        } catch (...) {
            throw detail::Failure::current(name, "provider");
        }
    }
};

}  // namespace polyglue::bridge

#endif
