#ifndef POLYGLUE_JNI_HOST_HPP
#define POLYGLUE_JNI_HOST_HPP

#include <jni.h>

#include <cstdint>
#include <polyglue/host-attachment.hpp>
#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

// The one attachment of the JVM in the process runtime. Kotlin and Java bind their implementations and observations in it.
class Host {
   public:
    static Status scope(JNIEnv* env, abi::Token& output) noexcept {
        JavaVM* vm = nullptr;
        return env->GetJavaVM(&vm) == JNI_OK ? attachment().scope(vm, output) : Status::InvalidState;
    }

    static Status scope(JNIEnv* env, jlongArray output) noexcept {
        if (!Values::matches<4>(env, output)) {
            return Status::InvalidArgument;
        }

        abi::Token token{};
        const auto status = scope(env, token);

        if (status != Status::Ok) {
            return status;
        }

        return Values::writeToken(env, output, token) ? Status::Ok : Status::InvalidArgument;
    }

    // Holds a ticket the JVM keeps, so a call through it fails once the JVM closes.
    static Status hold(JNIEnv* env, abi::Token ticket) noexcept {
        abi::Token token{};
        const auto status = scope(env, token);
        return status == Status::Ok ? static_cast<Status>(polyglue_attachment_hold(token, ticket, nullptr)) : status;
    }

    static Status close(jlong timeoutMilliseconds) noexcept {
        return timeoutMilliseconds < 0 ? Status::InvalidArgument : attachment().close(static_cast<std::uint64_t>(timeoutMilliseconds));
    }

   private:
    // The JVM knows the threads that belong to it.
    static std::uint8_t POLYGLUE_CALL isCurrent(void* vm) noexcept {
        void* environment = nullptr;
        return static_cast<JavaVM*>(vm)->GetEnv(&environment, JNI_VERSION_1_6) == JNI_OK ? 1 : 0;
    }

    static detail::HostAttachment& attachment() noexcept {
        static detail::HostAttachment stored(isCurrent);
        return stored;
    }
};

}  // namespace polyglue::jni

#endif
