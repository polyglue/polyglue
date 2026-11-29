#include "provider.hpp"

#include <utility>

namespace polyglue {

Provider::Provider(std::shared_ptr<Context> context, pg_provider_descriptor descriptor)
    : context_(std::move(context)), descriptor_(descriptor) {}

Provider::~Provider() {
    if (!accepted_) {
        return;
    }

    descriptor_.destroy(descriptor_.cookie);
    context_->live_providers.fetch_sub(1, std::memory_order_release);
}

void Provider::accept() noexcept {
    context_->live_providers.fetch_add(1, std::memory_order_relaxed);
    accepted_ = true;
}

const pg_provider_descriptor& Provider::descriptor() const noexcept {
    return descriptor_;
}

}  // namespace polyglue
