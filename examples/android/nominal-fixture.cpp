#include <array>
#include <polyglue/jni-values.hpp>

#include "../nominal/modes-interop.h"

namespace pg_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_modes_1bindings_ConfigurationBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_bindCppConfiguration(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    pg_token context{};

    if (!pg_jni::read_token(env, input, context)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token owner{};
    const auto status = bind_cpp_configuration(context, &owner);
    return pg_jni::status_word(status == PG_OK ? pg_jni::publish_owner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyKotlinConfiguration(JNIEnv* env, jobject, jlongArray input) {
    pg_token owner{};

    if (!pg_jni::read_token(env, input, owner)) {
        return PG_INVALID_ARGUMENT;
    }

    return pg_jni::status_word(verify_foreign_configuration(owner));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyRejectedNominalWords(JNIEnv* env, jobject, jlongArray owner) {
    const auto input = env->NewLongArray(2);

    if (input == nullptr) {
        return PG_RESOURCE_EXHAUSTED;
    }

    const auto output = env->NewLongArray(2);

    if (output == nullptr) {
        return PG_RESOURCE_EXHAUSTED;
    }

    const std::array<jlong, 2> malformed_enum{0x100000007ll, 0};
    if (!pg_jni::write(env, input, malformed_enum)) {
        return PG_INTERNAL_ERROR;
    }

    if (Java_polyglue_example_modes_1bindings_ConfigurationBinding_nativeInvoke(env, nullptr, owner, 0, input, nullptr, output, nullptr) != PG_INVALID_ARGUMENT) {
        return PG_INTERNAL_ERROR;
    }

    const std::array<jlong, 2> malformed_flags{7, 0x100000001ll};
    if (!pg_jni::write(env, input, malformed_flags)) {
        return PG_INTERNAL_ERROR;
    }

    return Java_polyglue_example_modes_1bindings_ConfigurationBinding_nativeInvoke(env, nullptr, owner, 0, input, nullptr, output, nullptr) == PG_INVALID_ARGUMENT ? PG_OK : PG_INTERNAL_ERROR;
}
