#include "async-operation.hpp"

#include <utility>

namespace polyglue {

AsyncOperation::AsyncOperation(std::shared_ptr<Context> context, polyglue_contract_id contract) noexcept : context(std::move(context)), contract(contract) {
    this->context->live_operations.fetch_add(1, std::memory_order_relaxed);
}

AsyncOperation::~AsyncOperation() {
    notification.reset();
    payload.reset();
    work.reset();
    context->retire(context->live_operations);
}

void AsyncOperation::track() noexcept {
    link = &context->pending_operations;
    stored_next = *link;

    if (stored_next != nullptr) {
        stored_next->link = &stored_next;
    }

    *link = this;
}

void AsyncOperation::untrack() noexcept {
    if (link == nullptr) {
        return;
    }

    *link = stored_next;

    if (stored_next != nullptr) {
        stored_next->link = link;
    }

    link = nullptr;
    stored_next = nullptr;
}

void AsyncOperation::settle(polyglue_status status) noexcept {
    terminal = status;
    untrack();

    if (cancellation_observer && cancellation_observer->queued) {
        cancellation->pending.erase(cancellation_observer->position);
    }

    cancellation_observer.reset();
}

bool AsyncOperation::stop_requested() const noexcept {
    return terminal == POLYGLUE_CANCELLED || context->closing || (cancellation && cancellation->requested);
}

}  // namespace polyglue
