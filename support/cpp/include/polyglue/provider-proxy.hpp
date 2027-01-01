#ifndef POLYGLUE_PROVIDER_PROXY_HPP
#define POLYGLUE_PROVIDER_PROXY_HPP

#include <polyglue/abi.h>

#include <polyglue/async-abi.hpp>
#include <polyglue/async-completion.hpp>
#include <polyglue/owner.hpp>
#include <polyglue/runtime.hpp>
#include <utility>

namespace polyglue::detail {

// What a proxy knows of the object behind the runtime. It stands beside the interface of the app and never derives from it, so its names meet no method of the IDL.
class ProviderProxy {
   public:
    ProviderProxy(Owner owner, abi::Token attachment) : storedOwner(std::move(owner)) { Runtime::hold(storedOwner.token(), attachment); }
    virtual ~ProviderProxy() = default;

    abi::Token token() const noexcept { return storedOwner.token(); }

    template <typename Method, typename... Arguments>
    typename Method::Result call(Arguments&&... arguments) const {
        return Method::call(token(), std::forward<Arguments>(arguments)...);
    }

    template <typename Method, typename... Arguments>
    void start(Completion<typename Method::Result> completion, Arguments&&... arguments) const {
        AsyncAbi::forward(AsyncAbi::future<typename Method::Result>(Method::start(token(), std::forward<Arguments>(arguments)...)), std::move(completion));
    }

   private:
    const Owner storedOwner;
};

}  // namespace polyglue::detail

#endif
