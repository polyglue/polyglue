#ifndef POLYGLUE_ATTACHMENT_HPP
#define POLYGLUE_ATTACHMENT_HPP

#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>

#include "context.hpp"

namespace polyglue {

struct Attachment {
    explicit Attachment(std::shared_ptr<Context> owner) noexcept : context(std::move(owner)) {}

    bool drained() const noexcept {
        return live_providers.load(std::memory_order_acquire) == 0 && executions.load(std::memory_order_acquire) == 0;
    }

    std::shared_ptr<Context> context;
    std::atomic<std::uint64_t> live_providers{0};
    std::atomic<std::uint64_t> executions{0};
    bool closing = false;
};

}  // namespace polyglue

#endif
