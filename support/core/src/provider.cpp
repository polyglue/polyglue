#include "provider.hpp"

#include <utility>

namespace polyglue {

Provider::Provider(std::shared_ptr<Context> context, std::shared_ptr<Attachment> attachment, polyglue_provider_descriptor descriptor)
    : storedContext(std::move(context)), storedAttachment(std::move(attachment)), storedDescriptor(descriptor) {
    if (descriptor.viewCount != 0) {
        storedViews.assign(descriptor.views, descriptor.views + descriptor.viewCount);
    }

    storedDescriptor.viewCount = 0;
    storedDescriptor.views = nullptr;
}

Provider::~Provider() {
    if (!storedAccepted) {
        return;
    }

    storedDescriptor.destroy(storedDescriptor.cookie);

    if (storedAttachment) {
        storedContext->retire(storedAttachment->liveProviders);
    }

    storedContext->retire(storedContext->liveProviders);
}

bool Provider::accept() noexcept {
    if (!storedContext->reserve(ContextCounter::providers)) {
        return false;
    }

    if (storedAttachment) {
        storedAttachment->liveProviders.fetch_add(1, std::memory_order_relaxed);
    }

    storedAccepted = true;
    return true;
}

const polyglue_provider_descriptor& Provider::descriptor() const noexcept {
    return storedDescriptor;
}

const std::vector<polyglue_provider_view>& Provider::views() const noexcept {
    return storedViews;
}

Attachment* Provider::attachment() const noexcept {
    return storedAttachment.get();
}

}  // namespace polyglue
