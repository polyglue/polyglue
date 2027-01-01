#ifndef POLYGLUE_ATTACHMENT_HPP
#define POLYGLUE_ATTACHMENT_HPP

#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>

#include "context.hpp"
#include "correlation-ids.hpp"
#include "executor-binding.hpp"
#include "resource-budget.hpp"

namespace polyglue {

struct Attachment {
    Attachment(std::shared_ptr<Context> ownerContext, std::shared_ptr<ExecutorBinding> ownerExecutor, bool admitsAnyThread) : context(std::move(ownerContext)), owner(std::move(ownerExecutor)), anyThread(admitsAnyThread) {}

    bool drained() const noexcept {
        return liveProviders.load(std::memory_order_acquire) == 0 && executions.load(std::memory_order_acquire) == 0;
    }

    std::shared_ptr<Context> context;
    const std::uint64_t correlation = CorrelationIds::next();
    // The release of the attachment takes the executor, so nothing that still refers to the closed attachment keeps it.
    std::shared_ptr<ExecutorBinding> owner;
    const bool anyThread;
    std::atomic<std::uint64_t> liveProviders{0};
    std::atomic<std::uint64_t> executions{0};
    // The arguments of the async operations that the attachment has not finished.
    ResourceBudget queuedBytes{context->limits.limit(ContextBudget::attachmentQueuedBytes), &context->queuedBytes};
    bool closing = false;
};

}  // namespace polyglue

#endif
