#include <polyglue/jni-byte-arrays.hpp>
#include <polyglue/jni-values.hpp>

#include <system_error>
#include <thread>

#include "../native-values/values-interop.h"

namespace pg_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_generated_messages_StoreBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_bindCpp(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    pg_token context{};

    if (!pg_jni::read_token(env, input, context)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token owner{};
    const auto status = bind_cpp_value_store(context, &owner);
    return pg_jni::status_word(status == PG_OK ? pg_jni::publish_owner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_verifyKotlin(JNIEnv* env, jobject, jlongArray input) {
    pg_token owner{};

    if (!pg_jni::read_token(env, input, owner)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_status status = PG_INTERNAL_ERROR;

    try {
        std::thread worker([&] { status = verify_foreign_value_store(owner); });
        worker.join();
    } catch (const std::system_error&) {
        return PG_RESOURCE_EXHAUSTED;
    }

    return pg_jni::status_word(status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_release(JNIEnv* env, jobject, jlongArray input) {
    pg_token owner{};
    return pg_jni::read_token(env, input, owner) ? pg_jni::status_word(pg_provider_release(owner)) : PG_INVALID_ARGUMENT;
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_invokeText(JNIEnv* env, jobject, jlongArray owner, jobjectArray input_bytes) {
    const auto input = env->NewLongArray(1);

    if (input == nullptr) {
        return PG_RESOURCE_EXHAUSTED;
    }

    const auto output = env->NewLongArray(1);

    if (output == nullptr) {
        return PG_RESOURCE_EXHAUSTED;
    }

    const auto output_bytes = pg_jni::ByteArrays::create(env, 1);

    if (output_bytes == nullptr) {
        return PG_RESOURCE_EXHAUSTED;
    }

    return Java_polyglue_generated_messages_StoreBinding_nativeInvoke(env, nullptr, owner, 1, input, input_bytes, output, output_bytes);
}
