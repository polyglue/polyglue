#include <polyglue/cancellation.h>

#include <cstdint>
#include <polyglue/jni-cancellation.hpp>
#include <polyglue/jni-values.hpp>

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationSource_nativeCreate(JNIEnv* env, jclass, jlongArray context, jlongArray output) {
    polyglue_token runtime{};

    if (!polyglue_jni::Values::readToken(env, context, runtime)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token source{};
    const auto status = polyglue_cancel_source_create(runtime, &source);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(status);
    }

    return polyglue_jni::Values::statusWord(polyglue_jni::Cancellation::publishSource(env, output, source));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationSource_nativeToken(JNIEnv* env, jclass, jlongArray source, jlongArray output) {
    polyglue_token handle{};

    if (!polyglue_jni::Values::readToken(env, source, handle)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token token{};
    const auto status = polyglue_cancel_source_token(handle, &token);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(status);
    }

    return polyglue_jni::Values::statusWord(polyglue_jni::Cancellation::publishToken(env, output, token));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationSource_nativeRequest(JNIEnv* env, jclass, jlongArray source) {
    polyglue_token handle{};

    if (!polyglue_jni::Values::readToken(env, source, handle)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_cancel_source_request(handle));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationSource_nativeRelease(JNIEnv* env, jclass, jlongArray source) {
    polyglue_token handle{};

    if (!polyglue_jni::Values::readToken(env, source, handle)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_cancel_source_release(handle));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationToken_nativeRequested(JNIEnv* env, jclass, jlongArray token, jintArray output) {
    polyglue_token handle{};

    if (!polyglue_jni::Values::readToken(env, token, handle)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    uint8_t requested = 0;
    const auto status = polyglue_cancel_token_requested(handle, &requested);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(status);
    }

    const jint value = requested != 0 ? 1 : 0;
    env->SetIntArrayRegion(output, 0, 1, &value);
    return env->ExceptionCheck() ? POLYGLUE_INVALID_ARGUMENT : POLYGLUE_OK;
}

// A token that native code lends for one call is retained, so Kotlin keeps its own observation.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationToken_nativeRetain(JNIEnv* env, jclass, jlongArray borrowed, jlongArray output) {
    polyglue_token handle{};

    if (!polyglue_jni::Values::readToken(env, borrowed, handle)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token retained{};
    const auto status = polyglue_cancel_token_retain(handle, &retained);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(status);
    }

    return polyglue_jni::Values::statusWord(polyglue_jni::Cancellation::publishToken(env, output, retained));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationToken_nativeRelease(JNIEnv* env, jclass, jlongArray token) {
    polyglue_token handle{};

    if (!polyglue_jni::Values::readToken(env, token, handle)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_cancel_token_release(handle));
}
