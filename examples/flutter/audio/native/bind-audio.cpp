#include <polyglue/abi.h>
#include <polyglue/jni-load.h>

#include <polyglue/jni-thread.hpp>

namespace playback::flutter {

// The Java host that sets the Kotlin player as the audio service and the Kotlin layer as the playback owner, resolved once when the library loads.
class PlaybackHost {
   public:
    static inline JavaVM* vm = nullptr;
    static inline jclass host = nullptr;
    static inline jmethodID setAudio = nullptr;
    static inline jmethodID setOwner = nullptr;

    // Calls one of the host's static setters, which return the C ABI status code.
    static polyglue::Status call(jmethodID method) noexcept {
        if (vm == nullptr) {
            return polyglue::Status::InvalidState;
        }

        const polyglue::jni::Thread thread(vm);
        auto* env = thread.environment();

        if (env == nullptr) {
            return polyglue::Status::ProviderFailed;
        }

        auto status = static_cast<polyglue::Status>(env->CallStaticIntMethod(host, method));

        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            status = polyglue::Status::ProviderFailed;
        }

        return status;
    }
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
    const auto owner = env->GetStaticMethodID(type, "setOwner", "()I");

    if (method == nullptr || owner == nullptr) {
        return JNI_ERR;
    }

    const auto retained = static_cast<jclass>(env->NewGlobalRef(type));

    if (retained == nullptr) {
        return JNI_ERR;
    }

    PlaybackHost::vm = javaVm;
    PlaybackHost::host = retained;
    PlaybackHost::setAudio = method;
    PlaybackHost::setOwner = owner;
    return polyglue_jni_on_load(javaVm);
}

extern "C" JNIEXPORT void JNICALL JNI_OnUnload(JavaVM* javaVm, void*) {
    const polyglue::jni::Thread thread(javaVm);

    if (auto* env = thread.environment()) {
        env->DeleteGlobalRef(PlaybackHost::host);
    }
}

extern "C" JNIEXPORT polyglue_status POLYGLUE_CALL flutter_audio_set(void) {
    return PlaybackHost::call(PlaybackHost::setAudio);
}

extern "C" JNIEXPORT polyglue_status POLYGLUE_CALL flutter_owner_set_platform(void) {
    return PlaybackHost::call(PlaybackHost::setOwner);
}
