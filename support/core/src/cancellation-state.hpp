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
        counted = this->context->reserve(ContextCounter::cancellations);
    }

    ~CancellationState() {
        if (counted) {
            context->retire(context->liveCancellations);
        }
    }

    CancellationState(const CancellationState&) = delete;
    CancellationState& operator=(const CancellationState&) = delete;

    const std::shared_ptr<Context> context;
    CancellationObserver::Queue pending;
    bool requested = false;
    bool counted = false;
};

}  // namespace polyglue

#endif
