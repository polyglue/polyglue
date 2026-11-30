#ifndef POLYGLUE_JNI_REGISTRY_HPP
#define POLYGLUE_JNI_REGISTRY_HPP

#include <jni.h>
#include <polyglue/registry.h>

#include <cstdint>
#include <polyglue/jni-values.hpp>

namespace polyglue::jni {

// Kotlin passes no handle for the global registry, which is resolved for the duration of one call.
class Registry {
   public:
    template <typename Action>
    static polyglue_status with(JNIEnv* env, jlongArray handle, Action action) noexcept {
        if (handle != nullptr) {
            polyglue_token token{};
            return read_token(env, handle, token) ? action(token) : POLYGLUE_INVALID_ARGUMENT;
        }

        polyglue_token global{};
        const auto opened = polyglue_registry_global(&global);

        if (opened != POLYGLUE_OK) {
            return opened;
        }

        const auto status = action(global);
        const auto released = polyglue_registry_release(global);
        return status != POLYGLUE_OK ? status : released;
    }

    static polyglue_status add(JNIEnv* env, jlongArray handle, polyglue_service_key key, jlongArray owner, jint policy, jlongArray registration) noexcept {
        polyglue_token provider{};

        if (!matches<4>(env, registration) || !read_token(env, owner, provider)) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        return with(env, handle, [&](polyglue_token registry) noexcept {
            polyglue_token token{};
            const auto status = polyglue_registry_register(registry, key, provider, static_cast<std::uint32_t>(policy), &token);

            if (status != POLYGLUE_OK) {
                return status;
            }

            if (!write_token(env, registration, token)) {
                (void)polyglue_registration_release(token);
                return POLYGLUE_INVALID_ARGUMENT;
            }

            return POLYGLUE_OK;
        });
    }

    static polyglue_status get(JNIEnv* env, jlongArray handle, polyglue_service_key key, jint mode, jlongArray owner) noexcept {
        if (!matches<4>(env, owner)) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        return with(env, handle, [&](polyglue_token registry) noexcept {
            polyglue_token token{};
            const auto status = polyglue_registry_get(registry, key, static_cast<std::uint32_t>(mode), &token);
            return status == POLYGLUE_OK ? publish_owner(env, owner, token) : status;
        });
    }

    static polyglue_status contains(JNIEnv* env, jlongArray handle, polyglue_service_key key, jintArray present) noexcept {
        if (present == nullptr || env->GetArrayLength(present) != 1) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        return with(env, handle, [&](polyglue_token registry) noexcept {
            std::uint8_t found = 0;
            const auto status = polyglue_registry_contains(registry, key, &found);

            if (status != POLYGLUE_OK) {
                return status;
            }

            const jint value = found;
            env->SetIntArrayRegion(present, 0, 1, &value);
            return env->ExceptionCheck() ? POLYGLUE_INVALID_ARGUMENT : POLYGLUE_OK;
        });
    }
};

}  // namespace polyglue::jni

#endif
