#ifndef POLYGLUE_ATTACHMENT_HPP
#define POLYGLUE_ATTACHMENT_HPP

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>

#include "context.hpp"
#include "executor-binding.hpp"

namespace polyglue {

struct Attachment {
    Attachment(std::shared_ptr<Context> owner_context, std::shared_ptr<ExecutorBinding> owner_executor) noexcept : context(std::move(owner_context)), owner(std::move(owner_executor)) {}

    bool drained() const noexcept {
        return live_providers.load(std::memory_order_acquire) == 0 && executions.load(std::memory_order_acquire) == 0;
    }

    std::shared_ptr<Context> context;
    const std::shared_ptr<ExecutorBinding> owner;
    std::map<std::string, std::shared_ptr<ExecutorBinding>> named;
    std::atomic<std::uint64_t> live_providers{0};
    std::atomic<std::uint64_t> executions{0};
    bool closing = false;
};

}  // namespace polyglue

#endif
