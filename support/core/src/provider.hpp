#ifndef POLYGLUE_PROVIDER_HPP
#define POLYGLUE_PROVIDER_HPP

#include <polyglue/abi.h>

#include <memory>
#include <vector>

#include "attachment.hpp"
#include "context.hpp"

namespace polyglue {

class Provider {
   public:
    Provider(std::shared_ptr<Context> context, std::shared_ptr<Attachment> attachment, abi::ProviderDescriptor descriptor);
    ~Provider();

    Provider(const Provider&) = delete;
    Provider& operator=(const Provider&) = delete;

    bool accept() noexcept;
    const abi::ProviderDescriptor& descriptor() const noexcept;
    Attachment* attachment() const noexcept;
    const std::vector<abi::ProviderView>& views() const noexcept;

   private:
    std::shared_ptr<Context> storedContext;
    std::shared_ptr<Attachment> storedAttachment;
    abi::ProviderDescriptor storedDescriptor;
    std::vector<abi::ProviderView> storedViews;
    bool storedAccepted = false;
};

}  // namespace polyglue

#endif
