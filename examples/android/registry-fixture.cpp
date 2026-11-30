#include <jni.h>

#include <polyglue/jni-values.hpp>
#include <string>

#include "services-host.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_RegistryChecks_nativeStart(JNIEnv*, jobject) {
    return polyglue::jni::status_word(services_start());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_RegistryChecks_nativePlayMedia(JNIEnv* env, jobject, jbyteArray url_bytes) {
    if (url_bytes == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    std::string url(static_cast<std::size_t>(env->GetArrayLength(url_bytes)), '\0');
    env->GetByteArrayRegion(url_bytes, 0, static_cast<jsize>(url.size()), reinterpret_cast<jbyte*>(url.data()));

    if (env->ExceptionCheck()) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue::jni::status_word(services_play_media(url.c_str()));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_RegistryChecks_nativeStop(JNIEnv*, jobject) {
    return polyglue::jni::status_word(services_stop());
}
