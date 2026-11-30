#ifndef POLYGLUE_PROVIDER_PROXY_HPP
#define POLYGLUE_PROVIDER_PROXY_HPP

#include <polyglue/abi.h>

namespace polyglue {

// Every generated synchronous proxy exposes the provider it forwards to, so an upcast proxy is exported and downcast through the same provider.
class ProviderProxy {
   public:
    virtual ~ProviderProxy() = default;

    virtual pg_token token() const noexcept = 0;
};

}  // namespace polyglue

#endif
