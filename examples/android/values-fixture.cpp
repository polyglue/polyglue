#include <polyglue/jni-byte-arrays.hpp>
#include <polyglue/jni-values.hpp>
#include <system_error>
#include <thread>

#include "../native-values/values-interop.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_generated_messages_StoreBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

namespace polyglue::example {

// Sends packed text straight to the generated JNI call of the current store service, so the checks can feed it malformed input.
class PackedText {
   public:
    static jint invoke(JNIEnv* env, jobjectArray inputBytes) {
        const auto owner = env->NewLongArray(4);
        const auto input = env->NewLongArray(1);
        const auto output = env->NewLongArray(1);
        const auto outputBytes = polyglue_jni::ByteArrays::create(env, 1);

        if (owner == nullptr || input == nullptr || output == nullptr || outputBytes == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        polyglue_token token{};
        const auto found = get_value_store_service(&token);

        if (found != POLYGLUE_OK) {
            return polyglue_jni::Values::statusWord(found);
        }

        const auto status = polyglue_jni::Values::writeToken(env, owner, token) ? Java_polyglue_generated_messages_StoreBinding_nativeInvoke(env, nullptr, owner, 1, input, inputBytes, output, outputBytes) : polyglue_jni::Values::statusWord(POLYGLUE_INTERNAL_ERROR);
        const auto released = polyglue_provider_release(token);
        return released == POLYGLUE_OK ? status : polyglue_jni::Values::statusWord(released);
    }
};

}  // namespace polyglue::example

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_setCpp(JNIEnv*, jobject) {
    return polyglue_jni::Values::statusWord(set_cpp_value_store_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_verifyKotlin(JNIEnv*, jobject) {
    polyglue_status status = POLYGLUE_INTERNAL_ERROR;

    try {
        std::thread worker([&] { status = verify_value_store_service(); });
        worker.join();
    } catch (const std::system_error&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return polyglue_jni::Values::statusWord(status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_invokeText(JNIEnv* env, jobject, jobjectArray inputBytes) {
    return polyglue::example::PackedText::invoke(env, inputBytes);
}
