#include <memory>
#include <polyglue/jni/native.hpp>

using polyglue::jni::Native;

extern "C" {

JNIEXPORT void JNICALL Java_polyglue_support_NativeObject_nativeRelease(JNIEnv*, jobject, jlong address) {
    Native::at(address)->release();
}

JNIEXPORT void JNICALL Java_polyglue_support_NativeObject_nativeDestroy(JNIEnv*, jclass, jlong address) {
    const std::unique_ptr<Native> owned(Native::at(address));
}

}
