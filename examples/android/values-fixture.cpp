#include <polyglue/jni-byte-arrays.hpp>
#include <polyglue/jni-values.hpp>

#include <system_error>
#include <thread>

#include "../native-values/values-interop.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_generated_messages_StoreBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_bindCpp(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    polyglue_token context{};

    if (!polyglue_jni::read_token(env, input, context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = bind_cpp_value_store(context, &owner);
    return polyglue_jni::status_word(status == POLYGLUE_OK ? polyglue_jni::publish_owner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_verifyKotlin(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token owner{};

    if (!polyglue_jni::read_token(env, input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_status status = POLYGLUE_INTERNAL_ERROR;

    try {
        std::thread worker([&] { status = verify_foreign_value_store(owner); });
        worker.join();
    } catch (const std::system_error&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return polyglue_jni::status_word(status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_release(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token owner{};
    return polyglue_jni::read_token(env, input, owner) ? polyglue_jni::status_word(polyglue_provider_release(owner)) : POLYGLUE_INVALID_ARGUMENT;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_invokeText(JNIEnv* env, jobject, jlongArray owner, jobjectArray input_bytes) {
    const auto input = env->NewLongArray(1);

    if (input == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    const auto output = env->NewLongArray(1);

    if (output == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    const auto output_bytes = polyglue_jni::ByteArrays::create(env, 1);

    if (output_bytes == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return Java_polyglue_generated_messages_StoreBinding_nativeInvoke(env, nullptr, owner, 1, input, input_bytes, output, output_bytes);
}
