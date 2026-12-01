#include <polyglue/jni-values.hpp>

#include "../native-optional/managed-fixture.h"

namespace polyglue_jni = polyglue::jni;

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeSetCpp(JNIEnv*, jobject) {
    return polyglue_jni::Values::statusWord(polyglue_optional_fixture_set_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeVerify(JNIEnv*, jobject) {
    return polyglue_jni::Values::statusWord(polyglue_optional_fixture_verify_service());
}
