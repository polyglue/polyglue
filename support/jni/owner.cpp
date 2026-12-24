#include <polyglue/async.h>

#include <polyglue/jni-async-consumer.hpp>
#include <polyglue/jni-host.hpp>
#include <polyglue/jni-provider.hpp>
#include <polyglue/jni-signal.hpp>

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueProvider_nativeHold(JNIEnv* env, jclass, jlongArray ticket) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, ticket, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Host::hold(env, token));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueProvider_nativeRelease(JNIEnv* env, jclass, jlongArray owner) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, owner, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue_provider_release(token, nullptr));
}

// A provider reference that native code lends for one call is retained, so Kotlin owns its own reference.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_PolyGlueProvider_nativeRetain(JNIEnv* env, jclass, jlongArray borrowed, jlongArray retained) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, borrowed, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    polyglue::abi::Token copy{};
    const auto status = polyglue_provider_retain(token, &copy, nullptr);

    if (status != polyglue::Status::Ok) {
        return polyglue::jni::Values::statusWord(status);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Values::publishOwner(env, retained, copy));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_ServiceRegistry_nativeDrain(JNIEnv* env, jclass) {
    const auto status = polyglue::jni::AsyncConsumer::drain(env);
    return polyglue::jni::Values::statusWord(status == polyglue::Status::Ok ? polyglue::jni::Provider::drain(env) : status);
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_support_AsyncProvider_nativeCancelled(JNIEnv* env, jclass, jlongArray execution) {
    polyglue::abi::Token token{};
    uint8_t cancelled = 0;
    return !polyglue::jni::Values::readToken(env, execution, token) || polyglue_async_execution_cancelled(token, &cancelled, nullptr) != polyglue::Status::Ok || cancelled ? JNI_TRUE : JNI_FALSE;
}

// Tells the JVM implementation of a running operation when its caller cancels it, at once if that already happened. Ending the execution retires the watch.
extern "C" JNIEXPORT jint JNICALL Java_polyglue_support_AsyncProvider_nativeWatch(JNIEnv* env, jclass, jlongArray execution, jobject signal) {
    polyglue::abi::Token token{};

    if (!polyglue::jni::Values::readToken(env, execution, token)) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(polyglue::jni::Signal::watch(env, token, signal, polyglue_async_execution_watch));
}
