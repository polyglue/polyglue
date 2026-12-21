#ifndef POLYGLUE_ATTACHMENT_HPP
#define POLYGLUE_ATTACHMENT_HPP

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>

#include "context.hpp"
#include "correlation-ids.hpp"
#include "executor-binding.hpp"

namespace polyglue {

struct Attachment {
    Attachment(std::shared_ptr<Context> ownerContext, std::shared_ptr<ExecutorBinding> ownerExecutor, bool admitsAnyThread) noexcept : context(std::move(ownerContext)), owner(std::move(ownerExecutor)), anyThread(admitsAnyThread) {}

    bool drained() const noexcept {
        return liveProviders.load(std::memory_order_acquire) == 0 && executions.load(std::memory_order_acquire) == 0;
    }

    std::shared_ptr<Context> context;
    const std::uint64_t correlation = CorrelationIds::next();
    const std::shared_ptr<ExecutorBinding> owner;
    const bool anyThread;
    std::map<std::string, std::shared_ptr<ExecutorBinding>> named;
    std::atomic<std::uint64_t> liveProviders{0};
    std::atomic<std::uint64_t> executions{0};
    bool closing = false;
};

}  // namespace polyglue

#endif
