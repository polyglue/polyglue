#include <array>
#include <polyglue/jni-values.hpp>

#include "../nominal/modes-interop.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_modes_1bindings_ConfigurationBinding_nativeInvoke(JNIEnv*, jobject, jlongArray, jint, jlongArray, jobjectArray, jlongArray, jobjectArray);

namespace polyglue::example {

// Sends malformed enum and flags words through the generated JNI call of the current configuration service.
class RejectedNominalWords {
   public:
    static jint verify(JNIEnv* env) {
        const auto owner = env->NewLongArray(4);
        const auto input = env->NewLongArray(2);
        const auto output = env->NewLongArray(2);

        if (owner == nullptr || input == nullptr || output == nullptr) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }

        polyglue_token token{};
        const auto found = get_configuration_service(&token);

        if (found != POLYGLUE_OK) {
            return polyglue_jni::Values::statusWord(found);
        }

        const auto checked = check(env, token, owner, input, output);
        const auto released = polyglue_provider_release(token);
        return polyglue_jni::Values::statusWord(checked == POLYGLUE_OK ? released : checked);
    }

   private:
    static polyglue_status check(JNIEnv* env, const polyglue_token& token, jlongArray owner, jlongArray input, jlongArray output) {
        if (!polyglue_jni::Values::writeToken(env, owner, token)) {
            return POLYGLUE_INTERNAL_ERROR;
        }

        const std::array<jlong, 2> malformedEnum{0x100000007ll, 0};

        if (!polyglue_jni::Values::write(env, input, malformedEnum) || Java_polyglue_example_modes_1bindings_ConfigurationBinding_nativeInvoke(env, nullptr, owner, 0, input, nullptr, output, nullptr) != POLYGLUE_INVALID_ARGUMENT) {
            return POLYGLUE_INTERNAL_ERROR;
        }

        const std::array<jlong, 2> malformedFlags{7, 0x100000001ll};

        if (!polyglue_jni::Values::write(env, input, malformedFlags) || Java_polyglue_example_modes_1bindings_ConfigurationBinding_nativeInvoke(env, nullptr, owner, 0, input, nullptr, output, nullptr) != POLYGLUE_INVALID_ARGUMENT) {
            return POLYGLUE_INTERNAL_ERROR;
        }

        return POLYGLUE_OK;
    }
};

}  // namespace polyglue::example

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_setCppConfiguration(JNIEnv*, jobject) {
    return polyglue_jni::Values::statusWord(set_cpp_configuration_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyConfigurationService(JNIEnv*, jobject) {
    return polyglue_jni::Values::statusWord(verify_configuration_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyRejectedNominalWords(JNIEnv* env, jobject) {
    return polyglue::example::RejectedNominalWords::verify(env);
}
