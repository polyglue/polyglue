#include <memory>
#include <new>
#include <polyglue/jni-values.hpp>

#include "../native-arrays/array-provider.h"
#include "kotlin-list-provider.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_generated_arrays_StoreBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);
extern "C" JNIEXPORT jint JNICALL Java_polyglue_generated_arrays_ListStoreBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativePacked(JNIEnv* env, jobject, jlongArray owner, jint operation, jlongArray input, jobjectArray input_bytes, jlongArray output, jobjectArray output_bytes) {
    return Java_polyglue_generated_arrays_StoreBinding_nativeInvoke(env, nullptr, owner, operation, input, input_bytes, output, output_bytes);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativePackedList(JNIEnv* env, jobject, jlongArray owner, jint operation, jlongArray input, jobjectArray input_bytes, jlongArray output, jobjectArray output_bytes) {
    return Java_polyglue_generated_arrays_ListStoreBinding_nativeInvoke(env, nullptr, owner, operation, input, input_bytes, output, output_bytes);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativeBind(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    polyglue_token context{};

    if (!polyglue_jni::read_token(env, input, context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = polyglue_fixture_array_bind_cpp(context, &owner);
    return polyglue_jni::status_word(status == POLYGLUE_OK ? polyglue_jni::publish_owner(env, output, owner) : status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativeBindLists(JNIEnv* env, jobject, jlongArray input, jlongArray output) {
    polyglue_token context{};

    if (!polyglue_jni::read_token(env, input, context)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    try {
        std::unique_ptr<arrays::ListStore::Provider> provider = std::make_unique<KotlinListProvider>();
        polyglue_token owner{};
        const auto status = arrays::ListStore::bind(context, provider, &owner);
        return polyglue_jni::status_word(status == POLYGLUE_OK ? polyglue_jni::publish_owner(env, output, owner) : status);
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ArrayChecks_nativeRelease(JNIEnv* env, jobject, jlongArray input) {
    polyglue_token owner{};

    if (!polyglue_jni::read_token(env, input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_jni::status_word(polyglue_provider_release(owner));
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_ArrayChecks_nativeVerify(JNIEnv* env, jobject, jlongArray context_words, jlongArray owner_words) {
    polyglue_token context{};
    polyglue_token owner{};

    if (!polyglue_jni::read_token(env, context_words, context) || !polyglue_jni::read_token(env, owner_words, owner)) {
        return JNI_FALSE;
    }

    return polyglue_fixture_array_check_cpp(context, owner) ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL Java_polyglue_example_ArrayChecks_nativeVerifyLists(JNIEnv* env, jobject, jlongArray context_words, jlongArray owner_words) {
    polyglue_token context{};
    polyglue_token owner{};

    if (!polyglue_jni::read_token(env, context_words, context) || !polyglue_jni::read_token(env, owner_words, owner)) {
        return JNI_FALSE;
    }

    try {
        const auto store = arrays::ListStore::connect(context, owner);
        const auto echoed = store->echo(arrays::Series{});
        const auto good = store->inspect(std::vector<float>{1.5f, -2.0f, 1.5f});
        const auto bad = store->inspect(std::nullopt);
        const std::vector<double> inputs{0.5, -8.0, 0.5};
        const std::vector<std::string> names{std::string{"a\0b", 3}, "", std::string{"a\0b", 3}};
        const std::vector<std::vector<std::uint8_t>> blobs{{0, 255}, {}, {0, 255}};
        auto submitted = arrays::Series{};
        submitted.names = names;
        submitted.blobs = blobs;
        const auto transferred = store->transfer("x", submitted).get();
        const auto rejected = store->transfer("x", std::nullopt).get();
        const std::vector<std::vector<std::uint8_t>> expected_error{{0, 255}, {}};
        const bool matches = echoed.switches == std::vector<bool>{true, false, true} && echoed.exact == std::vector<std::uint64_t>{UINT64_MAX, UINT64_C(9007199254740993)} && !echoed.floats &&
                             good.isSuccess() && good.value() == std::vector<float>{1.5f, -2.0f, 1.5f} && !bad.isSuccess() && bad.error() == std::vector<bool>{true, false, true} &&
                             store->measure("x", inputs).get() == inputs && store->texts(names) == names &&
                             transferred.isSuccess() && transferred.value().names == names && transferred.value().blobs == blobs &&
                             !rejected.isSuccess() && rejected.error() == expected_error;
        return matches ? JNI_TRUE : JNI_FALSE;
    } catch (...) {
        return JNI_FALSE;
    }
}
