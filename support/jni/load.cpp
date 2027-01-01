#include <polyglue/jni/load.h>

#include <polyglue/jni/machine.hpp>

extern "C" JNIEXPORT jint JNICALL polyglue_jni_on_load(JavaVM* vm) {
    return polyglue::jni::Machine::load(vm);
}

#ifdef POLYGLUE_JNI_ON_LOAD
extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    return polyglue_jni_on_load(vm);
}
#endif
