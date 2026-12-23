#ifndef POLYGLUE_ATTACHMENT_LEASE_HPP
#define POLYGLUE_ATTACHMENT_LEASE_HPP

#include <atomic>
#include <memory>
#include <utility>

#include "attachment.hpp"

namespace polyglue {

// Counts one use of an attachment's executor outside the runtime lock, so the attachment drains only after that foreign code returned.
class AttachmentLease {
   public:
    AttachmentLease() noexcept = default;

    ~AttachmentLease() {
        if (storedAttachment) {
            storedAttachment->context->retire(storedAttachment->executions);
        }
    }

    AttachmentLease(const AttachmentLease&) = delete;
    AttachmentLease& operator=(const AttachmentLease&) = delete;

    // The caller holds the runtime lock and has checked that the attachment is open.
    void acquire(std::shared_ptr<Attachment> attachment) noexcept {
        storedAttachment = std::move(attachment);
        storedAttachment->executions.fetch_add(1, std::memory_order_relaxed);
    }

   private:
    std::shared_ptr<Attachment> storedAttachment;
};

}  // namespace polyglue

#endif
