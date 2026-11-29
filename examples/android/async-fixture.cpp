#include <polyglue/jni-values.hpp>
#include <thread>

#include "../native-async/managed-fixture.h"

namespace pg_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AsyncChecks_nativeBind(JNIEnv* env, jobject, jlongArray words, jboolean messages, jlongArray output) {
    pg_token context{};

    if (!pg_jni::read_token(env, words, context)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token owner{};
    const auto bind = messages == JNI_TRUE ? pg_async_fixture_bind_messages : pg_async_fixture_bind_sensor;
    const auto status = bind(context, &owner);
    return pg_jni::status_word(status == PG_OK ? pg_jni::publish_owner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AsyncChecks_nativeRelease(JNIEnv* env, jobject, jlongArray words) {
    pg_token owner{};

    if (!pg_jni::read_token(env, words, owner)) {
        return PG_INVALID_ARGUMENT;
    }

    return pg_jni::status_word(pg_provider_release(owner));
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_AsyncChecks_nativeEchoPending(JNIEnv*, jobject) {
    return pg_async_fixture_echo_pending() ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AsyncChecks_nativeFinishEcho(JNIEnv*, jobject) {
    pg_status status = PG_INTERNAL_ERROR;
    std::thread worker([&] { status = pg_async_fixture_finish_echo(); });
    worker.join();
    return pg_jni::status_word(status);
}
