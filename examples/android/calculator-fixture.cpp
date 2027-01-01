#include <jni.h>

#include "calculator-interop.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_setCppCalculator(JNIEnv*, jobject) {
    return static_cast<jint>(set_cpp_calculator_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyCalculatorService(JNIEnv*, jobject) {
    return static_cast<jint>(verify_calculator_service());
}
