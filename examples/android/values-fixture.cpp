#include <polyglue/jni-byte-arrays.hpp>
#include <polyglue/jni-values.hpp>
#include <system_error>
#include <thread>

#include "../native-values/values-interop.h"

extern "C" JNIEXPORT jint JNICALL Java_messages_StoreBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

namespace polyglue::example {

// Sends packed text straight to the generated JNI call of the current store service, so the checks can feed it malformed input.
class PackedText {
   public:
    static jint invoke(JNIEnv* env, jobjectArray inputBytes) {
        const auto owner = env->NewLongArray(4);
        const auto input = env->NewLongArray(1);
        const auto output = env->NewLongArray(1);
        const auto outputBytes = polyglue::jni::ByteArrays::create(env, 1);

        if (owner == nullptr || input == nullptr || output == nullptr || outputBytes == nullptr) {
            return polyglue::jni::Values::statusWord(Status::ResourceExhausted);
        }

        abi::Token token{};
        const auto found = get_value_store_service(&token);

        if (found != Status::Ok) {
            return polyglue::jni::Values::statusWord(found);
        }

        const auto status = polyglue::jni::Values::writeToken(env, owner, token) ? Java_messages_StoreBinding_nativeInvoke(env, nullptr, owner, 1, input, inputBytes, output, outputBytes) : polyglue::jni::Values::statusWord(Status::InternalError);
        const auto released = polyglue_provider_release(token, nullptr);
        return released == Status::Ok ? status : polyglue::jni::Values::statusWord(released);
    }
};

}  // namespace polyglue::example

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_setCpp(JNIEnv*, jobject) {
    return polyglue::jni::Values::statusWord(set_cpp_value_store_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_verifyKotlin(JNIEnv*, jobject) {
    polyglue::abi::Status status = polyglue::Status::InternalError;

    try {
        std::thread worker([&] { status = verify_value_store_service(); });
        worker.join();
    } catch (const std::system_error&) {
        return polyglue::jni::Values::statusWord(polyglue::Status::ResourceExhausted);
    }

    return polyglue::jni::Values::statusWord(status);
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ValueChecks_invokeText(JNIEnv* env, jobject, jobjectArray inputBytes) {
    return polyglue::example::PackedText::invoke(env, inputBytes);
}
