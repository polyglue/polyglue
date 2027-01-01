#ifndef POLYGLUE_BRIDGE_PROXY_HPP
#define POLYGLUE_BRIDGE_PROXY_HPP

#include <polyglue/abi.h>

#include <polyglue/owner.hpp>
#include <polyglue/provider-proxy.hpp>
#include <utility>

namespace polyglue::bridge {

// The base of the generated class that stands for an object behind the runtime, whichever language implements it. It declares nothing but its constructor, because a name of its own would hide a method of the IDL.
template <typename T>
class Proxy : public T, public detail::ProviderProxy {
   public:
    Proxy(detail::Owner owner, abi::Token attachment) : ProviderProxy(std::move(owner), attachment) {}
};

}  // namespace polyglue::bridge

#endif
