#include "async-operation.hpp"

#include <utility>

namespace polyglue {

AsyncOperation::AsyncOperation(std::shared_ptr<Context> context, polyglue_contract_id contract) noexcept : context(std::move(context)), contract(contract) {
    counted = this->context->reserve(ContextCounter::operations);
}

AsyncOperation::~AsyncOperation() {
    notification.reset();
    payload.reset();
    work.reset();
    if (counted) {
        context->retire(context->liveOperations);
    }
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

void AsyncOperation::settle(Status status) noexcept {
    terminal = status;
    untrack();

    if (cancellationObserver && cancellationObserver->queued) {
        cancellation->pending.erase(cancellationObserver->position);
    }

    cancellationObserver.reset();
}

bool AsyncOperation::stop_requested() const noexcept {
    return terminal == Status::Cancelled || context->closing || (cancellation && cancellation->requested);
}

}  // namespace polyglue
