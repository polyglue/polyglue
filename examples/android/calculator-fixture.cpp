#include <polyglue/jni-values.hpp>

#include "calculator-interop.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_setCppCalculator(JNIEnv*, jobject) {
    return polyglue_jni::Values::statusWord(set_cpp_calculator_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_CalculatorInstrumentation_verifyCalculatorService(JNIEnv*, jobject) {
    return polyglue_jni::Values::statusWord(verify_calculator_service());
}
