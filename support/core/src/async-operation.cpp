#include "async-operation.hpp"

#include <utility>

namespace polyglue {

AsyncOperation::AsyncOperation(std::shared_ptr<Context> context, abi::ContractId contract) noexcept : context(std::move(context)), contract(contract) {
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
    conclude();
}

void AsyncOperation::end() noexcept {
    executionEnded = true;
    conclude();
}

// The implementation still hears a stop after its consumer settled, so the context and the cancellation token keep the operation until its execution ended too.
void AsyncOperation::conclude() noexcept {
    if (terminal && executionEnded) {
        detach();
    }
}

void AsyncOperation::detach() noexcept {
    untrack();

    if (cancellationObserver && cancellationObserver->queued) {
        cancellation->pending.erase(cancellationObserver->position);
    }

    cancellationObserver.reset();
}

bool AsyncOperation::preparedFor(const Attachment& host) const noexcept {
    return phase == AsyncPhase::prepared && work->provider->attachment() == &host;
}

AsyncOperation* AsyncOperation::next() const noexcept {
    return storedNext;
}

bool AsyncOperation::stop_requested() const noexcept {
    return terminal == Status::Cancelled || context->closing || (cancellation && cancellation->requested);
}

}  // namespace polyglue
