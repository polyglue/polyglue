#include <array>
#include <polyglue/jni-values.hpp>

#include "../nominal/modes-interop.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_modes_1bindings_ConfigurationBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_bindCppConfiguration(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    polyglue_token context{};

    if (!polyglue_jni::Values::readToken(env, input, context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = bind_cpp_configuration(context, &owner);
    return polyglue_jni::Values::statusWord(status == POLYGLUE_OK ? polyglue_jni::Values::publishOwner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyKotlinConfiguration(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token owner{};

    if (!polyglue_jni::Values::readToken(env, input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::Values::statusWord(verify_foreign_configuration(owner));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyRejectedNominalWords(JNIEnv* env, jobject, jlongArray owner) {
    const auto input = env->NewLongArray(2);

    if (input == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    const auto output = env->NewLongArray(2);

    if (output == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    const std::array<jlong, 2> malformedEnum{0x100000007ll, 0};
    if (!polyglue_jni::Values::write(env, input, malformedEnum)) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    if (Java_polyglue_example_modes_1bindings_ConfigurationBinding_nativeInvoke(env, nullptr, owner, 0, input, nullptr, output, nullptr) != POLYGLUE_INVALID_ARGUMENT) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    const std::array<jlong, 2> malformedFlags{7, 0x100000001ll};
    if (!polyglue_jni::Values::write(env, input, malformedFlags)) {
        return POLYGLUE_INTERNAL_ERROR;
    }

    return Java_polyglue_example_modes_1bindings_ConfigurationBinding_nativeInvoke(env, nullptr, owner, 0, input, nullptr, output, nullptr) == POLYGLUE_INVALID_ARGUMENT ? POLYGLUE_OK : POLYGLUE_INTERNAL_ERROR;
}
