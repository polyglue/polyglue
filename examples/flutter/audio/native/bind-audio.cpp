#include <polyglue/abi.h>

#include <polyglue/jni-thread.hpp>

namespace playback::flutter {

// The Java host that sets the Kotlin player as the audio service, resolved once when the library loads.
class PlaybackHost {
   public:
    static inline JavaVM* vm = nullptr;
    static inline jclass host = nullptr;
    static inline jmethodID setAudio = nullptr;
};

}  // namespace playback::flutter

using playback::flutter::PlaybackHost;

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* javaVm, void*) {
    const polyglue::jni::Thread thread(javaVm);
    auto* env = thread.environment();

    if (env == nullptr) {
        return JNI_ERR;
    }

    const auto type = env->FindClass("polyglue/example/polyglue_flutter_audio/PlaybackHost");

    if (type == nullptr) {
        return JNI_ERR;
    }

    const auto method = env->GetStaticMethodID(type, "set", "()I");

    if (method == nullptr) {
        return JNI_ERR;
    }

    const auto retained = static_cast<jclass>(env->NewGlobalRef(type));

    if (retained == nullptr) {
        return JNI_ERR;
    }

    PlaybackHost::vm = javaVm;
    PlaybackHost::host = retained;
    PlaybackHost::setAudio = method;
    return JNI_VERSION_1_6;
}

extern "C" JNIEXPORT void JNICALL JNI_OnUnload(JavaVM* javaVm, void*) {
    const polyglue::jni::Thread thread(javaVm);

    if (auto* env = thread.environment()) {
        env->DeleteGlobalRef(PlaybackHost::host);
    }
}

extern "C" JNIEXPORT polyglue_status POLYGLUE_CALL polyglue_flutter_audio_set(void) {
    if (PlaybackHost::vm == nullptr) {
        return POLYGLUE_INVALID_STATE;
    }

    const polyglue::jni::Thread thread(PlaybackHost::vm);
    auto* env = thread.environment();

    if (env == nullptr) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    auto status = static_cast<polyglue_status>(env->CallStaticIntMethod(PlaybackHost::host, PlaybackHost::setAudio));

    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        status = POLYGLUE_PROVIDER_FAILED;
    }

    return status;
}
