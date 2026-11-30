#include <polyglue/jni-values.hpp>

#include "../native-optional/managed-fixture.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeBind(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    polyglue_token context{};

    if (!polyglue_jni::read_token(env, input, context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = polyglue_optional_fixture_bind(context, &owner);
    return polyglue_jni::status_word(status == POLYGLUE_OK ? polyglue_jni::publish_owner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeRelease(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token owner{};

    if (!polyglue_jni::read_token(env, input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::status_word(polyglue_provider_release(owner));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeVerify(JNIEnv* env, jobject, jlongArray control, jlongArray input) {
    polyglue_token context{};
    polyglue_token owner{};

    if (!polyglue_jni::read_token(env, control, context) || !polyglue_jni::read_token(env, input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::status_word(polyglue_optional_fixture_verify(context, owner));
}
