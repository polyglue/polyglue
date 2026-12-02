#include <polyglue/jni-load.h>

#include <polyglue/jni-creators.hpp>

extern "C" JNIEXPORT jint JNICALL polyglue_jni_on_load(JavaVM* vm) {
    JNIEnv* env = nullptr;

    if (vm == nullptr || vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        return JNI_ERR;
    }

    return polyglue::jni::Creators::load(vm, env);
}

#ifdef POLYGLUE_JNI_ON_LOAD
extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    return polyglue_jni_on_load(vm);
}
#endif
