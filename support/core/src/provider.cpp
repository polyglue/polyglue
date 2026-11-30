#include "provider.hpp"

#include <utility>

namespace polyglue {

Provider::Provider(std::shared_ptr<Context> context, std::shared_ptr<Attachment> attachment, polyglue_provider_descriptor descriptor)
    : context_(std::move(context)), attachment_(std::move(attachment)), descriptor_(descriptor) {
    if (descriptor.view_count != 0) {
        views_.assign(descriptor.views, descriptor.views + descriptor.view_count);
    }

    descriptor_.view_count = 0;
    descriptor_.views = nullptr;
}

Provider::~Provider() {
    if (!accepted_) {
        return;
    }

    descriptor_.destroy(descriptor_.cookie);

    if (attachment_) {
        context_->retire(attachment_->live_providers);
    }

    context_->retire(context_->live_providers);
}

void Provider::accept() noexcept {
    context_->live_providers.fetch_add(1, std::memory_order_relaxed);

    if (attachment_) {
        attachment_->live_providers.fetch_add(1, std::memory_order_relaxed);
    }

    accepted_ = true;
}

const polyglue_provider_descriptor& Provider::descriptor() const noexcept {
    return descriptor_;
}

const std::vector<polyglue_provider_view>& Provider::views() const noexcept {
    return views_;
}

Attachment* Provider::attachment() const noexcept {
    return attachment_.get();
}

}  // namespace polyglue
