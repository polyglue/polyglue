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
    static polyglue_status context(JNIEnv* env, jlongArray output) noexcept {
        if (!Values::matches<4>(env, output)) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        polyglue_token token{};
        const auto status = polyglue_runtime_context(&token);

        if (status != POLYGLUE_OK) {
            return status;
        }

        return Values::writeToken(env, output, token) ? POLYGLUE_OK : POLYGLUE_INVALID_ARGUMENT;
    }

    static polyglue_status set(JNIEnv* env, polyglue_service_key key, jlongArray owner) noexcept {
        polyglue_token provider{};
        return Values::readToken(env, owner, provider) ? polyglue_service_set(key, provider) : POLYGLUE_INVALID_ARGUMENT;
    }

    static polyglue_status get(JNIEnv* env, polyglue_service_key key, jlongArray owner) noexcept {
        if (!Values::matches<4>(env, owner)) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        polyglue_token token{};
        const auto status = polyglue_service_get(key, &token);
        return status == POLYGLUE_OK ? Values::publishOwner(env, owner, token) : status;
    }

    static polyglue_status contains(JNIEnv* env, polyglue_service_key key, jintArray present) noexcept {
        if (present == nullptr || env->GetArrayLength(present) != 1) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        std::uint8_t found = 0;
        const auto status = polyglue_service_contains(key, &found);

        if (status != POLYGLUE_OK) {
            return status;
        }

        const jint value = found;
        env->SetIntArrayRegion(present, 0, 1, &value);
        return env->ExceptionCheck() ? POLYGLUE_INVALID_ARGUMENT : POLYGLUE_OK;
    }

    static polyglue_status observe(JNIEnv* env, polyglue_service_key key, jobject observer, jlongArray observation) noexcept {
        polyglue_token scope{};

        if (!Values::matches<4>(env, observation)) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        auto status = polyglue_runtime_context(&scope);

        if (status != POLYGLUE_OK) {
            return status;
        }

        polyglue_notification notification{};
        status = ServiceObserver::create(env, observer, notification);

        if (status != POLYGLUE_OK) {
            return status;
        }

        polyglue_token token{};
        status = polyglue_service_observe(scope, key, &notification, &token);

        if (status != POLYGLUE_OK) {
            ServiceObserver::discard(notification);
            return status;
        }

        if (!Values::writeToken(env, observation, token)) {
            (void)polyglue_service_observation_close(token);
            return POLYGLUE_INVALID_ARGUMENT;
        }

        return POLYGLUE_OK;
    }
};

}  // namespace polyglue::jni

#endif
