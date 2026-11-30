#include <polyglue/jni-registry.hpp>

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeDefault(JNIEnv* env, jclass, jlongArray context, jlongArray handle) {
    polyglue_token scope{};

    if (!polyglue_jni::matches<4>(env, handle) || !polyglue_jni::read_token(env, context, scope)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token registry{};
    const auto status = polyglue_registry_default(scope, &registry);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::status_word(status);
    }

    if (!polyglue_jni::write_token(env, handle, registry)) {
        (void)polyglue_registry_release(registry);
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return POLYGLUE_OK;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeCreate(JNIEnv* env, jclass, jlongArray context, jlongArray handle) {
    polyglue_token scope{};

    if (!polyglue_jni::matches<4>(env, handle) || !polyglue_jni::read_token(env, context, scope)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token registry{};
    const auto status = polyglue_registry_create(scope, &registry);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::status_word(status);
    }

    if (!polyglue_jni::write_token(env, handle, registry)) {
        (void)polyglue_registry_close(registry);
        (void)polyglue_registry_release(registry);
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return POLYGLUE_OK;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeClose(JNIEnv* env, jclass, jlongArray handle) {
    polyglue_token registry{};
    return polyglue_jni::read_token(env, handle, registry) ? polyglue_jni::status_word(polyglue_registry_close(registry)) : POLYGLUE_INVALID_ARGUMENT;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeRelease(JNIEnv* env, jclass, jlongArray handle) {
    polyglue_token registry{};
    return polyglue_jni::read_token(env, handle, registry) ? polyglue_jni::status_word(polyglue_registry_release(registry)) : POLYGLUE_INVALID_ARGUMENT;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeReference(JNIEnv* env, jclass, jlongArray handle, jlongArray output) {
    if (!polyglue_jni::matches<4>(env, output)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto status = polyglue_jni::Registry::with(env, handle, [&](polyglue_token registry) noexcept {
        polyglue_token reference{};
        const auto referenced = polyglue_context_reference(registry, &reference);

        if (referenced != POLYGLUE_OK) {
            return referenced;
        }

        if (!polyglue_jni::write_token(env, output, reference)) {
            (void)polyglue_context_reference_release(reference);
            return POLYGLUE_INVALID_ARGUMENT;
        }

        return POLYGLUE_OK;
    });
    return polyglue_jni::status_word(status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueContextReference_nativeRelease(JNIEnv* env, jclass, jlongArray reference) {
    polyglue_token token{};
    return polyglue_jni::read_token(env, reference, token) ? polyglue_jni::status_word(polyglue_context_reference_release(token)) : POLYGLUE_INVALID_ARGUMENT;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistration_nativeUnregister(JNIEnv* env, jclass, jlongArray registration) {
    polyglue_token token{};
    return polyglue_jni::read_token(env, registration, token) ? polyglue_jni::status_word(polyglue_registry_unregister(token)) : POLYGLUE_INVALID_ARGUMENT;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistration_nativeRelease(JNIEnv* env, jclass, jlongArray registration) {
    polyglue_token token{};
    return polyglue_jni::read_token(env, registration, token) ? polyglue_jni::status_word(polyglue_registration_release(token)) : POLYGLUE_INVALID_ARGUMENT;
}
