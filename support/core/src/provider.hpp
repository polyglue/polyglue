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
    Provider(std::shared_ptr<Context> context, std::shared_ptr<Attachment> attachment, polyglue_provider_descriptor descriptor);
    ~Provider();

    Provider(const Provider&) = delete;
    Provider& operator=(const Provider&) = delete;

    void accept() noexcept;
    const polyglue_provider_descriptor& descriptor() const noexcept;
    Attachment* attachment() const noexcept;
    const std::vector<polyglue_provider_view>& views() const noexcept;

   private:
    std::shared_ptr<Context> storedContext;
    std::shared_ptr<Attachment> storedAttachment;
    polyglue_provider_descriptor storedDescriptor;
    std::vector<polyglue_provider_view> storedViews;
    bool storedAccepted = false;
};

}  // namespace polyglue

#endif
