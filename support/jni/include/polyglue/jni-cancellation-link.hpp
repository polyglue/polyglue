#ifndef POLYGLUE_JNI_CANCELLATION_LINK_HPP
#define POLYGLUE_JNI_CANCELLATION_LINK_HPP

#include <polyglue/cancellation.h>

#include <new>

namespace polyglue::jni {

// Requests a coroutine's cancellation source when a declared token is cancelled, so a Kotlin async call ends for either reason.
class CancellationLink {
   public:
    static Status link(abi::Token declared, abi::Token source, abi::Token& observer) noexcept {
        auto* target = new (std::nothrow) abi::Token(source);

        if (target == nullptr) {
            return Status::ResourceExhausted;
        }

        abi::Notification notification{target, notify, destroy};
        const auto status = static_cast<Status>(polyglue_cancel_token_subscribe(declared, &notification, &observer, nullptr));

        if (status != Status::Ok) {
            delete target;
        }

        return status;
    }

   private:
    // A source released after its call ended reports a stale handle, which needs no action.
    static void POLYGLUE_CALL notify(void* cookie) noexcept {
        polyglue_cancel_source_request(*static_cast<abi::Token*>(cookie), nullptr);
    }

    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        delete static_cast<abi::Token*>(cookie);
    }
};

}  // namespace polyglue::jni

#endif
