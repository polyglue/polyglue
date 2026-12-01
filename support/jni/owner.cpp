#include <polyglue/async.h>

#include <polyglue/jni-async-consumer.hpp>
#include <polyglue/jni-provider.hpp>

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueProvider_nativeRelease(JNIEnv* env, jclass, jlongArray owner) {
    polyglue_token token{};

    if (!polyglue_jni::Values::readToken(env, owner, token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_provider_release(token));
}

// A provider reference that native code lends for one call is retained, so Kotlin owns its own reference.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueProvider_nativeRetain(JNIEnv* env, jclass, jlongArray borrowed, jlongArray retained) {
    polyglue_token token{};

    if (!polyglue_jni::Values::readToken(env, borrowed, token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token copy{};
    const auto status = polyglue_provider_retain(token, &copy);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(status);
    }

    return polyglue_jni::Values::statusWord(polyglue_jni::Values::publishOwner(env, retained, copy));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeDrain(JNIEnv* env, jclass) {
    const auto status = polyglue_jni::AsyncConsumer::drain(env);
    return polyglue_jni::Values::statusWord(status == POLYGLUE_OK ? polyglue_jni::Provider::drain(env) : status);
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_support_AsyncProvider_nativeCancelled(JNIEnv* env, jclass, jlongArray execution) {
    polyglue_token token{};
    uint8_t cancelled = 0;
    return !polyglue_jni::Values::readToken(env, execution, token) || polyglue_async_execution_cancelled(token, &cancelled) != POLYGLUE_OK || cancelled ? JNI_TRUE : JNI_FALSE;
}
