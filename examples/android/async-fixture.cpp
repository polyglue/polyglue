#include <polyglue/jni-values.hpp>
#include <thread>

#include "../native-async/managed-fixture.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AsyncChecks_nativeBind(JNIEnv* env, jobject, jlongArray words, jboolean messages, jlongArray output) {
    polyglue_token context{};

    if (!polyglue_jni::Values::readToken(env, words, context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto bind = messages == JNI_TRUE ? polyglue_async_fixture_bind_messages : polyglue_async_fixture_bind_sensor;
    const auto status = bind(context, &owner);
    return polyglue_jni::Values::statusWord(status == POLYGLUE_OK ? polyglue_jni::Values::publishOwner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AsyncChecks_nativeRelease(JNIEnv* env, jobject, jlongArray words) {
    polyglue_token owner{};

    if (!polyglue_jni::Values::readToken(env, words, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_provider_release(owner));
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_AsyncChecks_nativeEchoPending(JNIEnv*, jobject) {
    return polyglue_async_fixture_echo_pending() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AsyncChecks_nativeFinishEcho(JNIEnv*, jobject) {
    polyglue_status status = POLYGLUE_INTERNAL_ERROR;
    std::thread worker([&] { status = polyglue_async_fixture_finish_echo(); });
    worker.join();
    return polyglue_jni::Values::statusWord(status);
}
