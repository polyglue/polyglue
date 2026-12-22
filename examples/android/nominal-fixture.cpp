#include <array>
#include <polyglue/jni-values.hpp>

#include "../nominal/household-interop.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_household_ConfigurationBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

namespace polyglue::example {

// Sends malformed enum and flags words through the generated JNI call of the current configuration service.
class RejectedNominalWords {
   public:
    static jint verify(JNIEnv* env) {
        const auto owner = env->NewLongArray(4);
        const auto input = env->NewLongArray(2);
        const auto output = env->NewLongArray(2);

        if (owner == nullptr || input == nullptr || output == nullptr) {
            return polyglue::jni::Values::statusWord(Status::ResourceExhausted);
        }

        abi::Token token{};
        const auto found = get_configuration_service(&token);

        if (found != Status::Ok) {
            return polyglue::jni::Values::statusWord(found);
        }

        const auto checked = check(env, token, owner, input, output);
        const auto released = polyglue_provider_release(token, nullptr);
        return polyglue::jni::Values::statusWord(checked == Status::Ok ? released : checked);
    }

   private:
    static Status check(JNIEnv* env, const abi::Token& token, jlongArray owner, jlongArray input, jlongArray output) {
        if (!polyglue::jni::Values::writeToken(env, owner, token)) {
            return Status::InternalError;
        }

        const std::array<jlong, 2> malformedEnum{0x100000007ll, 0};

        if (!polyglue::jni::Values::write(env, input, malformedEnum) || Java_polyglue_example_household_ConfigurationBinding_nativeInvoke(env, nullptr, owner, 0, input, nullptr, output, nullptr) != polyglue::jni::Values::statusWord(Status::InvalidArgument)) {
            return Status::InternalError;
        }

        const std::array<jlong, 2> malformedFlags{7, 0x100000001ll};

        if (!polyglue::jni::Values::write(env, input, malformedFlags) || Java_polyglue_example_household_ConfigurationBinding_nativeInvoke(env, nullptr, owner, 0, input, nullptr, output, nullptr) != polyglue::jni::Values::statusWord(Status::InvalidArgument)) {
            return Status::InternalError;
        }

        return Status::Ok;
    }
};

}  // namespace polyglue::example

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_setCppConfiguration(JNIEnv*, jobject) {
    return polyglue::jni::Values::statusWord(set_cpp_configuration_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyConfigurationService(JNIEnv*, jobject) {
    return polyglue::jni::Values::statusWord(verify_configuration_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyRejectedNominalWords(JNIEnv* env, jobject) {
    return polyglue::example::RejectedNominalWords::verify(env);
}
