#include <polyglue/cancellation.h>

#include <cstdint>
#include <polyglue/jni-cancellation.hpp>
#include <polyglue/jni-values.hpp>

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationSource_nativeCreate(JNIEnv* env, jclass, jlongArray context, jlongArray output) {
    polyglue::abi::Token runtime{};

    if (!polyglue::jni::Values::readToken(env, context, runtime)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token source{};
    const auto status = polyglue_cancel_source_create(runtime, &source, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Cancellation::publishSource(env, output, source));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationSource_nativeToken(JNIEnv* env, jclass, jlongArray source, jlongArray output) {
    polyglue::abi::Token handle{};

    if (!polyglue::jni::Values::readToken(env, source, handle)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token token{};
    const auto status = polyglue_cancel_source_token(handle, &token, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Cancellation::publishToken(env, output, token));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationSource_nativeRequest(JNIEnv* env, jclass, jlongArray source) {
    polyglue::abi::Token handle{};

    if (!polyglue::jni::Values::readToken(env, source, handle)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_cancel_source_request(handle, nullptr));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationSource_nativeRelease(JNIEnv* env, jclass, jlongArray source) {
    polyglue::abi::Token handle{};

    if (!polyglue::jni::Values::readToken(env, source, handle)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_cancel_source_release(handle, nullptr));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationToken_nativeRequested(JNIEnv* env, jclass, jlongArray token, jintArray output) {
    polyglue::abi::Token handle{};

    if (!polyglue::jni::Values::readToken(env, token, handle)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    uint8_t requested = 0;
    const auto status = polyglue_cancel_token_requested(handle, &requested, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    const jint value = requested != 0 ? 1 : 0;
    env->SetIntArrayRegion(output, 0, 1, &value);
    return polyglue::jni::Values::statusWord(env->ExceptionCheck() ? polyglue::Status::InvalidArgument : polyglue::Status::Ok);
}

// A token that native code lends for one call is retained, so Kotlin keeps its own observation.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationToken_nativeRetain(JNIEnv* env, jclass, jlongArray borrowed, jlongArray output) {
    polyglue::abi::Token handle{};

    if (!polyglue::jni::Values::readToken(env, borrowed, handle)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token retained{};
    const auto status = polyglue_cancel_token_retain(handle, &retained, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Cancellation::publishToken(env, output, retained));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_CancellationToken_nativeRelease(JNIEnv* env, jclass, jlongArray token) {
    polyglue::abi::Token handle{};

    if (!polyglue::jni::Values::readToken(env, token, handle)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_cancel_token_release(handle, nullptr));
}
