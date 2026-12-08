#include <jni.h>

#include <polyglue/jni-values.hpp>
#include <string>

#include "player-core.h"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_PlayerChecks_nativeStart(JNIEnv*, jobject) {
    return polyglue::jni::Values::statusWord(player_core_start());
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_PlayerChecks_nativePlay(JNIEnv* env, jobject, jbyteArray urlBytes) {
    if (urlBytes == nullptr) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    std::string url(static_cast<std::size_t>(env->GetArrayLength(urlBytes)), '\0');
    env->GetByteArrayRegion(urlBytes, 0, static_cast<jsize>(url.size()), reinterpret_cast<jbyte*>(url.data()));

    if (env->ExceptionCheck()) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    return polyglue::jni::Values::statusWord(player_core_play(url.c_str()));
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_PlayerChecks_nativePosition(JNIEnv* env, jobject, jdoubleArray output) {
    if (output == nullptr || env->GetArrayLength(output) != 1) {
        return polyglue::jni::Values::statusWord(polyglue::Status::InvalidArgument);
    }

    double position = 0;
    const auto status = player_core_position(&position);

    if (status == polyglue::Status::Ok) {
        const jdouble value = position;
        env->SetDoubleArrayRegion(output, 0, 1, &value);
    }

    return polyglue::jni::Values::statusWord(status);
}
