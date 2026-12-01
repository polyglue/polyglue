#include <polyglue/jni-thread.hpp>
#include <polyglue/jni-values.hpp>

namespace playback::flutter {

// The Java host that binds the Kotlin player, resolved once when the library loads.
class PlaybackHost {
   public:
    static inline JavaVM* vm = nullptr;
    static inline jclass host = nullptr;
    static inline jmethodID bindAudio = nullptr;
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

    const auto method = env->GetStaticMethodID(type, "bind", "([J[J)I");

    if (method == nullptr) {
        return JNI_ERR;
    }

    const auto retained = static_cast<jclass>(env->NewGlobalRef(type));

    if (retained == nullptr) {
        return JNI_ERR;
    }

    PlaybackHost::vm = javaVm;
    PlaybackHost::host = retained;
    PlaybackHost::bindAudio = method;
    return JNI_VERSION_1_6;
}

extern "C" JNIEXPORT void JNICALL JNI_OnUnload(JavaVM* javaVm, void*) {
    const polyglue::jni::Thread thread(javaVm);

    if (auto* env = thread.environment()) {
        env->DeleteGlobalRef(PlaybackHost::host);
    }
}

extern "C" JNIEXPORT polyglue_status POLYGLUE_CALL polyglue_flutter_audio_bind(const polyglue_token* context, polyglue_token* output) {
    if (context == nullptr || output == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    if (PlaybackHost::vm == nullptr) {
        return POLYGLUE_INVALID_STATE;
    }

    const polyglue::jni::Thread thread(PlaybackHost::vm);
    auto* env = thread.environment();

    if (env == nullptr) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    if (env->PushLocalFrame(2) != JNI_OK) {
        env->ExceptionClear();
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    polyglue_status status = POLYGLUE_RESOURCE_EXHAUSTED;
    const auto control = env->NewLongArray(4);

    if (control != nullptr && polyglue::jni::Values::writeToken(env, control, *context)) {
        const auto owner = env->NewLongArray(4);

        if (owner != nullptr) {
            status = static_cast<polyglue_status>(env->CallStaticIntMethod(PlaybackHost::host, PlaybackHost::bindAudio, control, owner));

            if (env->ExceptionCheck() || (status == POLYGLUE_OK && !polyglue::jni::Values::readToken(env, owner, *output))) {
                status = POLYGLUE_PROVIDER_FAILED;
            }
        }
    }

    if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }

    env->PopLocalFrame(nullptr);
    return status;
}
