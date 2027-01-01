#ifndef POLYGLUE_BRIDGE_CALLBACK_HPP
#define POLYGLUE_BRIDGE_CALLBACK_HPP

#include <polyglue/abi.h>

#include <functional>
#include <memory>
#include <polyglue/async-abi.hpp>
#include <polyglue/async-callback.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/bridge/callback-scope.hpp>
#include <polyglue/bridge/pin.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/runtime-call.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/runtime.hpp>
#include <polyglue/type-contract.hpp>
#include <tuple>
#include <utility>

namespace polyglue::bridge {

// Moves callbacks to and from the runtime. A callback of another language belongs to its attachment, so it fails once that language closes.
template <typename Function>
class Callback {
   public:
    // An owner of a callback of this program.
    static detail::Owner bind(Function function) { return create(std::move(function), detail::Runtime::attachment(), false); }

    // An owner of a callback of another language.
    static detail::Owner host(Function function, abi::Token attachment) { return create(std::move(function), attachment, true); }

    // The callback an owner names: the function itself when it belongs to this program, and one that calls through the runtime otherwise.
    static Function open(abi::Token owner) {
        {
            const Pin<Table> pin(owner, contract);

            if (!pin.table().hosted) {
                return *static_cast<const Function*>(pin.cookie());
            }
        }

        return reference(detail::Owner::retain(owner), detail::Runtime::attachment());
    }

    // Calls the function of an owner in place, so a function with a state of its own keeps it from call to call.
    template <typename... Arguments>
    static decltype(auto) invoke(abi::Token owner, Arguments&&... arguments) {
        const Pin<Table> pin(owner, contract);
        return (*static_cast<const Function*>(pin.cookie()))(std::forward<Arguments>(arguments)...);
    }

    // A callback that a language keeps. Its calls enter the runtime and fail once the attachment of that language closes.
    static Function reference(detail::Owner owner, abi::Token attachment) {
        detail::Runtime::hold(owner.token(), attachment);
        return through(std::make_shared<const detail::Owner>(std::move(owner)), static_cast<const Function*>(nullptr));
    }

    // Starts an async callback, which stays in place until its answer like the object of an async method, together with the callbacks its caller lends.
    template <typename Result, typename... Arguments>
    static abi::Token start(abi::Token owner, const char* operation, std::shared_ptr<const CallbackScope> scope, Arguments... arguments) {
        // clang-format off
        return detail::AsyncAbi::start<Result>(owner, contract, sizeof(Table), operation, [scope = std::move(scope), arguments = std::tuple<Arguments...>(std::move(arguments)...)](const abi::AsyncInvocation& invocation, Completion<Result> completion) mutable {
            std::apply([&](Arguments&... values) { static_cast<const Function*>(invocation.cookie)->run(std::move(values)..., std::move(completion)); }, arguments);
        });
        // clang-format on
    }

   private:
    struct Table {
        abi::AbiHeader header;
        bool hosted;
    };

    static constexpr abi::ContractId contract = detail::TypeContract<Function>::value;

    static const abi::AbiHeader* table(bool hosted) {
        static constexpr Table tables[]{{{abi::abiVersion, sizeof(Table)}, false}, {{abi::abiVersion, sizeof(Table)}, true}};
        return &tables[hosted ? 1 : 0].header;
    }

    static detail::Owner create(Function function, abi::Token scope, bool hosted) {
        if (!function) {
            throw RuntimeError(Status::InvalidArgument);
        }

        auto holder = std::make_unique<Function>(std::move(function));
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, table(hosted), holder.get(), Callback::destroy, 0, nullptr};
        abi::Token owner{};
        detail::RuntimeCall runtime;
        runtime.require(polyglue_provider_create(scope, &descriptor, &owner, runtime.details()));
        (void)holder.release();
        return detail::Owner(owner);
    }

    static void POLYGLUE_CALL destroy(void* cookie) noexcept { const std::unique_ptr<Function> owned(static_cast<Function*>(cookie)); }

    template <typename Result, typename... Arguments>
    static Function through(std::shared_ptr<const detail::Owner> owner, const std::function<Result(Arguments...)>*) {
        // clang-format off
        return [owner = std::move(owner)](Arguments... arguments) { return invoke(owner->token(), std::move(arguments)...); };
        // clang-format on
    }

    template <typename Result, typename... Arguments>
    static Function through(std::shared_ptr<const detail::Owner> owner, const AsyncCallback<Result(Arguments...)>*) {
        // clang-format off
        return Function::starting([owner = std::move(owner)](Arguments... arguments) { return detail::AsyncAbi::future<Result>(start<Result, Arguments...>(owner->token(), "", nullptr, std::move(arguments)...)); });
        // clang-format on
    }
};

}  // namespace polyglue::bridge

#endif
