#ifndef POLYGLUE_BRIDGE_STATIC_METHOD_HPP
#define POLYGLUE_BRIDGE_STATIC_METHOD_HPP

#include <cstddef>
#include <polyglue/bridge/callback-scope.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/failure.hpp>
#include <utility>

namespace polyglue::bridge {

template <Name Identity, auto Function, typename Type, std::size_t... Kept>
class StaticMethodCall;

// A synchronous static method: its name in the IDL, its function and the positions of the callbacks it may keep.
template <Name Identity, auto Function, std::size_t... Kept>
using StaticMethod = StaticMethodCall<Identity, Function, decltype(Function), Kept...>;

template <Name Identity, auto Function, typename R, typename... Arguments, std::size_t... Kept>
class StaticMethodCall<Identity, Function, R (*)(Arguments...), Kept...> {
   public:
    using Result = R;
    using Signature = R(Arguments...);
    static constexpr const char* name = Identity.text;

    static R call(Arguments... arguments) {
        return run(std::index_sequence_for<Arguments...>(), std::move(arguments)...);
    }

   private:
    static constexpr bool keeps(std::size_t position) noexcept { return ((position == Kept) || ...); }

    template <std::size_t... Index>
    static R run(std::index_sequence<Index...>, Arguments... arguments) {
        try {
            CallbackScope scope;
            return Function(scope.template lendUnless<keeps(Index)>(std::move(arguments))...);
        } catch (...) {
            throw detail::Failure::current(name, "provider");
        }
    }
};

}  // namespace polyglue::bridge

#endif
