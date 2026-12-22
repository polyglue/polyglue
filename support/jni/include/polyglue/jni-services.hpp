#ifndef POLYGLUE_JNI_SERVICES_HPP
#define POLYGLUE_JNI_SERVICES_HPP

#include <jni.h>
#include <polyglue/service.h>

#include <cstdint>
#include <polyglue/jni-service-observer.hpp>
#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

// The JNI side of the generated Kotlin service functions. Each one works on the slot named by a generated key.
class Services {
   public:
    static Status context(JNIEnv* env, jlongArray output) noexcept {
        if (!Values::matches<4>(env, output)) {
            return Status::InvalidArgument;
        }

        abi::Token token{};
        const auto status = static_cast<Status>(polyglue_runtime_context(&token, nullptr));

        if (status != Status::Ok) {
            return status;
        }

        return Values::writeToken(env, output, token) ? Status::Ok : Status::InvalidArgument;
    }

    static Status set(JNIEnv* env, abi::ServiceKey key, jlongArray owner) noexcept {
        abi::Token provider{};
        return Values::readToken(env, owner, provider) ? static_cast<Status>(polyglue_service_set(key, provider, nullptr)) : Status::InvalidArgument;
    }

    static Status get(JNIEnv* env, abi::ServiceKey key, jlongArray owner) noexcept {
        if (!Values::matches<4>(env, owner)) {
            return Status::InvalidArgument;
        }

        abi::Token token{};
        const auto status = static_cast<Status>(polyglue_service_get(key, &token, nullptr));
        return status == Status::Ok ? Values::publishOwner(env, owner, token) : status;
    }

    static Status contains(JNIEnv* env, abi::ServiceKey key, jintArray present) noexcept {
        if (present == nullptr || env->GetArrayLength(present) != 1) {
            return Status::InvalidArgument;
        }

        std::uint8_t found = 0;
        const auto status = static_cast<Status>(polyglue_service_contains(key, &found, nullptr));

        if (status != Status::Ok) {
            return status;
        }

        const jint value = found;
        env->SetIntArrayRegion(present, 0, 1, &value);
        return env->ExceptionCheck() ? Status::InvalidArgument : Status::Ok;
    }

    static Status observe(JNIEnv* env, abi::ServiceKey key, jobject observer, jlongArray observation) noexcept {
        abi::Token scope{};

        if (!Values::matches<4>(env, observation)) {
            return Status::InvalidArgument;
        }

        auto status = static_cast<Status>(polyglue_runtime_context(&scope, nullptr));

        if (status != Status::Ok) {
            return status;
        }

        abi::Notification notification{};
        status = ServiceObserver::create(env, observer, notification);

        if (status != Status::Ok) {
            return status;
        }

        abi::Token token{};
        status = static_cast<Status>(polyglue_service_observe(scope, key, &notification, &token, nullptr));

        if (status != Status::Ok) {
            ServiceObserver::discard(notification);
            return status;
        }

        if (!Values::writeToken(env, observation, token)) {
            (void)polyglue_service_observation_close(token, nullptr);
            return Status::InvalidArgument;
        }

        return Status::Ok;
    }
};

}  // namespace polyglue::jni

#endif
