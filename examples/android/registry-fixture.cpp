#include <jni.h>

#include <polyglue/jni-global-references.hpp>
#include <polyglue/jni-values.hpp>
#include <string>

#include "services-core.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_RegistryChecks_nativeStart(JNIEnv*, jobject) {
    return polyglue::jni::Values::statusWord(services_start());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_RegistryChecks_nativePlayMedia(JNIEnv* env, jobject, jbyteArray urlBytes) {
    if (urlBytes == nullptr) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    std::string url(static_cast<std::size_t>(env->GetArrayLength(urlBytes)), '\0');
    env->GetByteArrayRegion(urlBytes, 0, static_cast<jsize>(url.size()), reinterpret_cast<jbyte*>(url.data()));

    if (env->ExceptionCheck()) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(services_play_media(url.c_str()));
}

// The registry check reads how many JNI global references the support holds, to prove they return to their baseline.
extern "C" JNIEXPORT jlong JNICALL Java_polyglue_example_RegistryChecks_nativeGlobalReferences(JNIEnv*, jobject) {
    return static_cast<jlong>(polyglue::jni::GlobalReferences::live());
}
