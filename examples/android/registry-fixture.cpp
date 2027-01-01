#include <jni.h>

#include <polyglue/jni/global.hpp>
#include <string>

#include "services-core.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_RegistryChecks_nativeStart(JNIEnv*, jobject) {
    return static_cast<jint>(services_start());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_RegistryChecks_nativePlayMedia(JNIEnv* env, jobject, jbyteArray urlBytes) {
    if (urlBytes == nullptr) {
        return static_cast<jint>(polyglue::Status::InvalidArgument);
    }

    std::string url(static_cast<std::size_t>(env->GetArrayLength(urlBytes)), '\0');
    env->GetByteArrayRegion(urlBytes, 0, static_cast<jsize>(url.size()), reinterpret_cast<jbyte*>(url.data()));

    if (env->ExceptionCheck()) {
        return static_cast<jint>(polyglue::Status::InvalidArgument);
    }

    return static_cast<jint>(services_play_media(url.c_str()));
}

// The registry check reads how many JNI global references the support holds, to prove they return to their baseline.
extern "C" JNIEXPORT jlong JNICALL Java_polyglue_example_RegistryChecks_nativeGlobalReferences(JNIEnv*, jobject) {
    return static_cast<jlong>(polyglue::jni::Global::live());
}
