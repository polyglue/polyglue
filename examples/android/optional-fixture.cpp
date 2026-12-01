#include <polyglue/jni-values.hpp>

#include "../native-optional/managed-fixture.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeBind(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    polyglue_token context{};

    if (!polyglue_jni::Values::readToken(env, input, context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = polyglue_optional_fixture_bind(context, &owner);
    return polyglue_jni::Values::statusWord(status == POLYGLUE_OK ? polyglue_jni::Values::publishOwner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeRelease(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token owner{};

    if (!polyglue_jni::Values::readToken(env, input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_provider_release(owner));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeVerify(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token owner{};

    if (!polyglue_jni::Values::readToken(env, input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(polyglue_optional_fixture_verify(owner));
}
