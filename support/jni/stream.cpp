#include <polyglue/service.h>
#include <polyglue/stream.h>

#include <cstdint>
#include <polyglue/jni-errors.hpp>
#include <polyglue/jni-host.hpp>
#include <polyglue/jni-signal.hpp>
#include <polyglue/jni-values.hpp>

// Kotlin subscribes to a stream source it hands over, and the source ticket is released whether or not the subscription succeeds. A source that is never subscribed is released through nativeRelease when the collector frees its flow.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSubscription_nativeSubscribe(JNIEnv* env, jclass, jlongArray source, jlongArray output) {
    polyglue::abi::Token ticket{};

    if (!polyglue::jni::Values::readToken(env, source, ticket)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token subscription{};
    const auto status = polyglue_stream_subscribe(ticket, &subscription, nullptr);
    const auto released = polyglue_stream_release(ticket, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    const auto held = released == polyglue::Status::Ok ? polyglue::jni::Host::hold(env, subscription) : static_cast<polyglue::Status>(released);

    if (held != polyglue::Status::Ok || !polyglue::jni::Values::writeToken(env, output, subscription)) {
        polyglue_stream_cancel(subscription, nullptr);
        polyglue_stream_release(subscription, nullptr);
        return polyglue::jni::Values::statusWord(held != polyglue::Status::Ok ? held : polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::Status::Ok);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSubscription_nativeRequest(JNIEnv* env, jclass, jlongArray subscription, jlong count) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, subscription, token) || count < 0) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_stream_request(token, static_cast<std::uint64_t>(count), nullptr));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSubscription_nativeWatch(JNIEnv* env, jclass, jlongArray subscription, jobject signal) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, subscription, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Signal::watch(env, token, signal, polyglue_stream_watch));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSubscription_nativeCancel(JNIEnv* env, jclass, jlongArray subscription) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, subscription, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_stream_cancel(token, nullptr));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSubscription_nativeRelease(JNIEnv* env, jclass, jlongArray ticket) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, ticket, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_stream_release(token, nullptr));
}

// Creates a stream for a Kotlin or Java producer in the process runtime and writes its producer and source tickets.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSink_nativeCreate(JNIEnv* env, jclass, jlongArray producer, jlongArray source) {
    polyglue::abi::Token context{};
    const auto opened = polyglue_runtime_context(&context, nullptr);

    if (opened != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(opened);
    }

    polyglue::abi::Token producerTicket{};
    polyglue::abi::Token sourceTicket{};
    const auto status = polyglue_stream_create(context, polyglue::abi::streamDefaultCapacity, &producerTicket, &sourceTicket, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    if (!polyglue::jni::Values::writeToken(env, producer, producerTicket) || !polyglue::jni::Values::writeToken(env, source, sourceTicket)) {
        polyglue_stream_end(producerTicket, polyglue::Status::Cancelled, nullptr);
        polyglue_stream_release(producerTicket, nullptr);
        polyglue_stream_release(sourceTicket, nullptr);
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::Status::Ok);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSink_nativeWatch(JNIEnv* env, jclass, jlongArray producer, jobject signal) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, producer, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Signal::watch(env, token, signal, polyglue_stream_producer_watch));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSink_nativeWatchCancel(JNIEnv* env, jclass, jlongArray producer, jobject signal) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, producer, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Signal::watch(env, token, signal, polyglue_stream_producer_cancel_watch));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSink_nativeEnd(JNIEnv* env, jclass, jlongArray producer, jint status) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, producer, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_stream_end(token, static_cast<polyglue::Status>(status), nullptr));
}

// A failed JVM producer ends the stream with the details it wrote into three UTF-8 slots. Without memory for them the stream still ends with the status.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSink_nativeFail(JNIEnv* env, jclass, jlongArray producer, jint status, jobjectArray failure) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, producer, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::ErrorDetails* details = nullptr;
    polyglue::jni::Errors::publish(env, failure, static_cast<polyglue::Status>(status), &details, "");

    if (details == nullptr) {
        return polyglue::jni::Values::statusWord(polyglue_stream_end(token, static_cast<polyglue::Status>(status), nullptr));
    }

    return polyglue::jni::Values::statusWord(polyglue_stream_fail(token, details, nullptr));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_StreamSink_nativeRelease(JNIEnv* env, jclass, jlongArray producer) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, producer, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_stream_release(token, nullptr));
}
