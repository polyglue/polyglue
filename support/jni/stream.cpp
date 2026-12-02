#include <polyglue/stream.h>

#include <cstdint>
#include <polyglue/jni-stream-signal.hpp>
#include <polyglue/jni-values.hpp>

namespace polyglue_jni = polyglue::jni;

// Kotlin subscribes to a stream source it hands over, and the source ticket is released whether or not the subscription succeeds. A source that is never subscribed is released through nativeRelease when the collector frees its flow.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamFlow_nativeSubscribe(JNIEnv* env, jclass, jlongArray source, jlongArray output) {
    polyglue_token ticket{};

    if (!polyglue_jni::Values::readToken(env, source, ticket)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token subscription{};
    const auto status = polyglue_stream_subscribe(ticket, &subscription);
    const auto released = polyglue_stream_release(ticket);

    if (status != POLYGLUE_OK) {
        return polyglue_jni::Values::statusWord(status);
    }

    if (released != POLYGLUE_OK || !polyglue_jni::Values::writeToken(env, output, subscription)) {
        polyglue_stream_cancel(subscription);
        polyglue_stream_release(subscription);
        return polyglue_jni::Values::statusWord(released != POLYGLUE_OK ? released : POLYGLUE_INVALID_ARGUMENT);
    }

    return POLYGLUE_OK;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamFlow_nativeRequest(JNIEnv* env, jclass, jlongArray subscription, jlong count) {
    polyglue_token token{};

    if (!polyglue_jni::Values::readToken(env, subscription, token) || count < 0) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_stream_request(token, static_cast<std::uint64_t>(count)));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamFlow_nativeWatch(JNIEnv* env, jclass, jlongArray subscription, jobject signal) {
    polyglue_token token{};

    if (!polyglue_jni::Values::readToken(env, subscription, token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_jni::StreamSignal::watch(env, token, signal));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamFlow_nativeCancel(JNIEnv* env, jclass, jlongArray subscription) {
    polyglue_token token{};

    if (!polyglue_jni::Values::readToken(env, subscription, token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_stream_cancel(token));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamFlow_nativeRelease(JNIEnv* env, jclass, jlongArray ticket) {
    polyglue_token token{};

    if (!polyglue_jni::Values::readToken(env, ticket, token)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_stream_release(token));
}
