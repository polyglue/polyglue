#ifndef POLYGLUE_CANCELLATION_STATE_HPP
#define POLYGLUE_CANCELLATION_STATE_HPP

#include <memory>
#include <utility>

#include "cancellation-observer.hpp"
#include "context.hpp"

namespace polyglue {

class CancellationState {
   public:
    explicit CancellationState(std::shared_ptr<Context> context) noexcept : context(std::move(context)) {
        this->context->live_cancellations.fetch_add(1, std::memory_order_relaxed);
    }

    ~CancellationState() {
        context->live_cancellations.fetch_sub(1, std::memory_order_release);
    }

    CancellationState(const CancellationState&) = delete;
    CancellationState& operator=(const CancellationState&) = delete;

    const std::shared_ptr<Context> context;
    CancellationObserver::Queue pending;
    bool requested = false;
};

}  // namespace polyglue

#endif
