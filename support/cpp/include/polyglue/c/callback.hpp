#ifndef POLYGLUE_C_CALLBACK_HPP
#define POLYGLUE_C_CALLBACK_HPP

#include <polyglue/abi.h>

#include <cstddef>
#include <memory>
#include <polyglue/bridge/callback-call.hpp>
#include <polyglue/bridge/callback.hpp>
#include <polyglue/bridge/name.hpp>
#include <polyglue/c/function.hpp>
#include <polyglue/c/outcall.hpp>
#include <polyglue/failure.hpp>
#include <polyglue/runtime.hpp>
#include <utility>

namespace polyglue::c {

// The function and the cookie of a callback the app wrote in C, which its copies share.
template <typename Function>
class Closure {
   public:
    Closure(Function function, void* cookie, polyglue_destroy destroy) : storedState(std::make_shared<State>(function, cookie, destroy)) {}

    template <typename... Values>
    polyglue_status operator()(Values... values) const {
        return storedState->function(storedState->cookie, values...);
    }

    // The app keeps the cookie of a callback that was never made.
    void abandon() const noexcept { storedState->destroy = nullptr; }

   private:
    struct State {
        State(Function function, void* cookie, polyglue_destroy destroy) noexcept : function(function), cookie(cookie), destroy(destroy) {}
        State(const State&) = delete;
        State& operator=(const State&) = delete;

        ~State() {
            if (destroy != nullptr) {
                destroy(cookie);
            }
        }

        Function function;
        void* cookie;
        polyglue_destroy destroy;
    };

    std::shared_ptr<State> storedState;
};

// Calls such a function with the arguments of the callback.
template <typename Signature, typename Function>
class Target {
   public:
    explicit Target(Closure<Function> closure) : storedClosure(std::move(closure)) {}

    template <typename... Arguments>
    auto call(const char* name, const Arguments&... arguments) const {
        return Outcall<Signature>::call(name, storedClosure, arguments...);
    }

    template <typename... Arguments>
    void start(const char* name, Arguments&&... arguments) const {
        Outcall<Signature>::start(name, storedClosure, std::forward<Arguments>(arguments)...);
    }

   private:
    Closure<Function> storedClosure;
};

// The C functions of a callback of the IDL.
template <bridge::Name Identity, typename Type, std::size_t... Kept>
class Callback : public Function<bridge::CallbackCall<Identity, Type, Kept...>> {
   public:
    using Call = bridge::CallbackCall<Identity, Type, Kept...>;

    template <typename Function>
    static polyglue_status implement(Function function, void* cookie, polyglue_destroy destroy, const polyglue_token* scope, polyglue_token* callback, polyglue_error_details** details) noexcept {
        if (details != nullptr) {
            *details = nullptr;
        }

        try {
            Check::require(function != nullptr);
            Check::empty(callback);
            const auto attachment = scope == nullptr ? detail::Runtime::attachment() : *scope;
            const Closure<Function> closure(function, cookie, destroy);

            try {
                *callback = bridge::Callback<Type>::host(Call::wrap(Target<typename Call::Signature, Function>(closure)), attachment).release();
            } catch (...) {
                closure.abandon();
                throw;
            }

            return Status::Ok;
        } catch (...) {
            return detail::Failure::publish(details, detail::Failure::current(Identity.text, "create"));
        }
    }
};

}  // namespace polyglue::c

#endif
