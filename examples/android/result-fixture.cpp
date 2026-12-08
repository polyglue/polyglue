#include <polyglue/jni-values.hpp>

#include "../native-result/managed-fixture.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ResultChecks_nativeSetCpp(JNIEnv*, jobject) {
    return polyglue::jni::Values::statusWord(polyglue_result_fixture_set_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ResultChecks_nativeVerify(JNIEnv*, jobject) {
    return polyglue::jni::Values::statusWord(polyglue_result_fixture_verify_service());
}
