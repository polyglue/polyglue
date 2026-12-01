#include <jni.h>

#include <polyglue/jni-global-references.hpp>

// The meter check reads how many JNI global references the support holds, to prove a closure that C++ retained is released exactly once.
extern "C" JNIEXPORT jlong JNICALL Java_polyglue_example_MeterChecks_nativeGlobalReferences(JNIEnv*, jobject) {
    return static_cast<jlong>(polyglue::jni::GlobalReferences::live());
}
