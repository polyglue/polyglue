#include "async-operation.hpp"

#include <utility>

namespace polyglue {

AsyncOperation::AsyncOperation(std::shared_ptr<Context> context, pg_contract_id contract) noexcept : context(std::move(context)), contract(contract) {
    this->context->live_operations.fetch_add(1, std::memory_order_relaxed);
}

AsyncOperation::~AsyncOperation() {
    notification.reset();
    payload.reset();
    work.reset();
    context->live_operations.fetch_sub(1, std::memory_order_release);
}

void AsyncOperation::track() noexcept {
    link_ = &context->pending_operations;
    next_ = *link_;

    if (next_ != nullptr) {
        next_->link_ = &next_;
    }

    *link_ = this;
}

void AsyncOperation::untrack() noexcept {
    if (link_ == nullptr) {
        return;
    }

    *link_ = next_;

    if (next_ != nullptr) {
        next_->link_ = link_;
    }

    link_ = nullptr;
    next_ = nullptr;
}

void AsyncOperation::settle(pg_status status) noexcept {
    terminal = status;
    untrack();

    if (cancellation_observer && cancellation_observer->queued) {
        cancellation->pending.erase(cancellation_observer->position);
    }

    cancellation_observer.reset();
}

bool AsyncOperation::stop_requested() const noexcept {
    return terminal == PG_CANCELLED || context->closing || (cancellation && cancellation->requested);
}

}  // namespace polyglue
