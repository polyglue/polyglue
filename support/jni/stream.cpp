#include <polyglue/stream.h>

#include <cstdint>
#include <polyglue/jni-stream-signal.hpp>
#include <polyglue/jni-values.hpp>

// Kotlin subscribes to a stream source it hands over, and the source ticket is released whether or not the subscription succeeds. A source that is never subscribed is released through nativeRelease when the collector frees its flow.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamFlow_nativeSubscribe(JNIEnv* env, jclass, jlongArray source, jlongArray output) {
    polyglue::abi::Token ticket{};

    if (!polyglue::jni::Values::readToken(env, source, ticket)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token subscription{};
    const auto status = polyglue_stream_subscribe(ticket, &subscription);
    const auto released = polyglue_stream_release(ticket);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    if (released != polyglue::Status::Ok || !polyglue::jni::Values::writeToken(env, output, subscription)) {
        polyglue_stream_cancel(subscription);
        polyglue_stream_release(subscription);
        return polyglue::jni::Values::statusWord(released != polyglue::Status::Ok ? released : polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::Status::Ok);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamFlow_nativeRequest(JNIEnv* env, jclass, jlongArray subscription, jlong count) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, subscription, token) || count < 0) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_stream_request(token, static_cast<std::uint64_t>(count)));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamFlow_nativeWatch(JNIEnv* env, jclass, jlongArray subscription, jobject signal) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, subscription, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::StreamSignal::watch(env, token, signal));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamFlow_nativeCancel(JNIEnv* env, jclass, jlongArray subscription) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, subscription, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_stream_cancel(token));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamFlow_nativeRelease(JNIEnv* env, jclass, jlongArray ticket) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, ticket, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_stream_release(token));
}
