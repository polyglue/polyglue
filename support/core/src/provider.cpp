#include "provider.hpp"

#include <utility>

namespace polyglue {

Provider::Provider(std::shared_ptr<Context> context, std::shared_ptr<Attachment> attachment, polyglue_provider_descriptor descriptor)
    : stored_context(std::move(context)), stored_attachment(std::move(attachment)), stored_descriptor(descriptor) {
    if (descriptor.view_count != 0) {
        stored_views.assign(descriptor.views, descriptor.views + descriptor.view_count);
    }

    stored_descriptor.view_count = 0;
    stored_descriptor.views = nullptr;
}

Provider::~Provider() {
    if (!stored_accepted) {
        return;
    }

    stored_descriptor.destroy(stored_descriptor.cookie);

    if (stored_attachment) {
        stored_context->retire(stored_attachment->live_providers);
    }

    stored_context->retire(stored_context->live_providers);
}

void Provider::accept() noexcept {
    stored_context->live_providers.fetch_add(1, std::memory_order_relaxed);

    if (stored_attachment) {
        stored_attachment->live_providers.fetch_add(1, std::memory_order_relaxed);
    }

    stored_accepted = true;
}

const polyglue_provider_descriptor& Provider::descriptor() const noexcept {
    return stored_descriptor;
}

const std::vector<polyglue_provider_view>& Provider::views() const noexcept {
    return stored_views;
}

Attachment* Provider::attachment() const noexcept {
    return stored_attachment.get();
}

}  // namespace polyglue
