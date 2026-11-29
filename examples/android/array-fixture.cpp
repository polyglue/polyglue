#include <polyglue/jni-values.hpp>

#include "../native-arrays/array-provider.h"

namespace pg_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_generated_arrays_StoreBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativePacked(JNIEnv* env, jobject, jlongArray owner, jint operation, jlongArray input, jobjectArray input_bytes, jlongArray output, jobjectArray output_bytes) {
    return Java_polyglue_generated_arrays_StoreBinding_nativeInvoke(env, nullptr, owner, operation, input, input_bytes, output, output_bytes);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativeBind(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    pg_token context{};

    if (!pg_jni::read_token(env, input, context)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token owner{};
    const auto status = pg_fixture_array_bind_cpp(context, &owner);
    return pg_jni::status_word(status == PG_OK ? pg_jni::publish_owner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativeRelease(JNIEnv* env, jobject, jlongArray input) {
    pg_token owner{};

    if (!pg_jni::read_token(env, input, owner)) {
        return PG_INVALID_ARGUMENT;
    }

    return pg_jni::status_word(pg_provider_release(owner));
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_ArrayChecks_nativeVerify(JNIEnv* env, jobject, jlongArray context_words, jlongArray owner_words) {
    pg_token context{};
    pg_token owner{};

    if (!pg_jni::read_token(env, context_words, context) || !pg_jni::read_token(env, owner_words, owner)) {
        return JNI_FALSE;
    }

    return pg_fixture_array_check_cpp(context, owner) ? JNI_TRUE : JNI_FALSE;
}
