#include <jni.h>

#include "../nominal/household-interop.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_setCppConfiguration(JNIEnv*, jobject) {
    return static_cast<jint>(set_cpp_configuration_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyConfigurationService(JNIEnv*, jobject) {
    return static_cast<jint>(verify_configuration_service());
}
