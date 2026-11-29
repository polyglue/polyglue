#include <polyglue/jni-values.hpp>

#include "../native-optional/managed-fixture.h"

namespace pg_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeBind(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    pg_token context{};

    if (!pg_jni::read_token(env, input, context)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token owner{};
    const auto status = pg_optional_fixture_bind(context, &owner);
    return pg_jni::status_word(status == PG_OK ? pg_jni::publish_owner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeRelease(JNIEnv* env, jobject, jlongArray input) {
    pg_token owner{};

    if (!pg_jni::read_token(env, input, owner)) {
        return PG_INVALID_ARGUMENT;
    }

    return pg_jni::status_word(pg_provider_release(owner));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeVerify(JNIEnv* env, jobject, jlongArray control, jlongArray input) {
    pg_token context{};
    pg_token owner{};

    if (!pg_jni::read_token(env, control, context) || !pg_jni::read_token(env, input, owner)) {
        return PG_INVALID_ARGUMENT;
    }

    return pg_jni::status_word(pg_optional_fixture_verify(context, owner));
}
