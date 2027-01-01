#include <jni.h>

#include "../native-optional/managed-fixture.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeSetCpp(JNIEnv*, jobject) {
    return static_cast<jint>(polyglue_optional_fixture_set_service());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_OptionalChecks_nativeVerify(JNIEnv*, jobject) {
    return static_cast<jint>(polyglue_optional_fixture_verify_service());
}
