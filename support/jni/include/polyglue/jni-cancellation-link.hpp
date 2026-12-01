#ifndef POLYGLUE_JNI_CANCELLATION_LINK_HPP
#define POLYGLUE_JNI_CANCELLATION_LINK_HPP

#include <polyglue/cancellation.h>

#include <new>

namespace polyglue::jni {

// Requests a coroutine's cancellation source when a declared token is cancelled, so a Kotlin async call ends for either reason.
class CancellationLink {
   public:
    static polyglue_status link(polyglue_token declared, polyglue_token source, polyglue_token& observer) noexcept {
        auto* target = new (std::nothrow) polyglue_token(source);

        if (target == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        polyglue_notification notification{target, notify, destroy};
        const auto status = polyglue_cancel_token_subscribe(declared, &notification, &observer);

        if (status != POLYGLUE_OK) {
            delete target;
        }

        return status;
    }

   private:
    // A source released after its call ended reports a stale handle, which needs no action.
    static void POLYGLUE_CALL notify(void* cookie) noexcept {
        polyglue_cancel_source_request(*static_cast<polyglue_token*>(cookie));
    }

    static void POLYGLUE_CALL destroy(void* cookie) noexcept {
        delete static_cast<polyglue_token*>(cookie);
    }
};

}  // namespace polyglue::jni

#endif
