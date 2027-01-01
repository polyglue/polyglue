#ifndef POLYGLUE_DART_WATCH_HPP
#define POLYGLUE_DART_WATCH_HPP

#include <polyglue/notification.h>

#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/dart/attachment.hpp>

namespace polyglue::dart {

// Posts a key to the isolate once, when the operation or the stream it watches retires its notification.
class Watch {
   public:
    template <typename Arm>
    static Status arm(Attachment& attachment, abi::Token target, std::uint32_t key, Arm watch) noexcept {
        auto pending = std::unique_ptr<Watch>(new (std::nothrow) Watch(attachment, key));

        if (!pending) {
            return Status::ResourceExhausted;
        }

        attachment.addPending();
        abi::Notification notification{pending.get(), Watch::notify, Watch::destroy};
        const auto status = static_cast<Status>(watch(target, &notification, nullptr));

        if (status != Status::Ok) {
            attachment.discardPending();
            return status;
        }

        (void)pending.release();
        return Status::Ok;
    }

   private:
    Watch(Attachment& attachment, std::uint32_t key) noexcept : storedAttachment(attachment), storedKey(key) {}

    static void POLYGLUE_CALL notify(void*) noexcept {}

    static void POLYGLUE_CALL destroy(void* data) noexcept {
        const std::unique_ptr<Watch> watch(static_cast<Watch*>(data));
        watch->storedAttachment.notifyAndRemovePending(watch->storedKey);
    }

    Attachment& storedAttachment;
    const std::uint32_t storedKey;
};

}  // namespace polyglue::dart

#endif
