#include <polyglue/jni-provider.hpp>
#include <polyglue/async.h>
#include <polyglue/jni-async-consumer.hpp>

namespace pg_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueProvider_nativeRetain(JNIEnv* env, jclass, jlongArray owner, jlongArray output) {
    pg_token token{};

    if (!pg_jni::matches<4>(env, output) || !pg_jni::read_token(env, owner, token)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token retained{};
    const auto status = pg_provider_retain(token, &retained);
    return pg_jni::status_word(status == PG_OK ? pg_jni::publish_owner(env, output, retained) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueProvider_nativeRelease(JNIEnv* env, jclass, jlongArray owner) {
    pg_token token{};

    if (!pg_jni::read_token(env, owner, token)) {
        return PG_INVALID_ARGUMENT;
    }

    return pg_jni::status_word(pg_provider_release(token));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueProvider_nativeDrain(JNIEnv* env, jclass) {
    const auto status = pg_jni::AsyncConsumer::drain(env);
    return pg_jni::status_word(status == PG_OK ? pg_jni::Provider::drain(env) : status);
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_support_AsyncProvider_nativeCancelled(JNIEnv* env, jclass, jlongArray execution) {
    pg_token token{};
    uint8_t cancelled = 0;
    return !pg_jni::read_token(env, execution, token) || pg_async_execution_cancelled(token, &cancelled) != PG_OK || cancelled ? JNI_TRUE : JNI_FALSE;
}
