#include "async-operation.hpp"

#include <utility>

namespace polyglue {

AsyncOperation::AsyncOperation(std::shared_ptr<Context> context, polyglue_contract_id contract) noexcept : context(std::move(context)), contract(contract) {
    this->context->liveOperations.fetch_add(1, std::memory_order_relaxed);
}

AsyncOperation::~AsyncOperation() {
    notification.reset();
    payload.reset();
    work.reset();
    context->retire(context->liveOperations);
}

void AsyncOperation::track() noexcept {
    link = &context->pendingOperations;
    storedNext = *link;

    if (storedNext != nullptr) {
        storedNext->link = &storedNext;
    }

    *link = this;
}

void AsyncOperation::untrack() noexcept {
    if (link == nullptr) {
        return;
    }

    *link = storedNext;

    if (storedNext != nullptr) {
        storedNext->link = link;
    }

    link = nullptr;
    storedNext = nullptr;
}

void AsyncOperation::settle(polyglue_status status) noexcept {
    terminal = status;
    untrack();

    if (cancellationObserver && cancellationObserver->queued) {
        cancellation->pending.erase(cancellationObserver->position);
    }

    cancellationObserver.reset();
}

bool AsyncOperation::stop_requested() const noexcept {
    return terminal == POLYGLUE_CANCELLED || context->closing || (cancellation && cancellation->requested);
}

}  // namespace polyglue
