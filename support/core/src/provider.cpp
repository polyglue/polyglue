#include "provider.hpp"

#include <utility>

namespace polyglue {

Provider::Provider(std::shared_ptr<Context> context, std::shared_ptr<Attachment> attachment, pg_provider_descriptor descriptor)
    : context_(std::move(context)), attachment_(std::move(attachment)), descriptor_(descriptor) {}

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

const pg_provider_descriptor& Provider::descriptor() const noexcept {
    return descriptor_;
}

Attachment* Provider::attachment() const noexcept {
    return attachment_.get();
}

}  // namespace polyglue
