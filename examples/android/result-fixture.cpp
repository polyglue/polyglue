#include <polyglue/jni-values.hpp>

#include "../native-result/managed-fixture.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ResultChecks_nativeSetCpp(JNIEnv*, jobject) {
    return polyglue_jni::Values::statusWord(polyglue_result_fixture_set_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_ResultChecks_nativeVerify(JNIEnv*, jobject) {
    return polyglue_jni::Values::statusWord(polyglue_result_fixture_verify_service());
}
