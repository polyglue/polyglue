#include <jni.h>

#include <playback/AudioPlayer.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <thread>

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AudioChecks_verifyPlayback(JNIEnv* env, jobject, jbyteArray pathBytes) {
    if (pathBytes == nullptr) {
        return static_cast<jint>(polyglue::Status::InvalidArgument);
    }

    try {
        std::string path(static_cast<std::size_t>(env->GetArrayLength(pathBytes)), '\0');
        env->GetByteArrayRegion(pathBytes, 0, static_cast<jsize>(path.size()), reinterpret_cast<jbyte*>(path.data()));

        if (env->ExceptionCheck()) {
            return static_cast<jint>(polyglue::Status::InvalidArgument);
        }

        polyglue::Status status = polyglue::Status::InternalError;

        {
            // clang-format off
            const std::jthread consumer([&] {
                try {
                    const auto player = polyglue::ServiceRegistry::get<playback::AudioPlayer>();
                    player->play(std::move(path)).get();
                    player->pause().get();
                    status = polyglue::Status::Ok;
                } catch (const polyglue::RuntimeError& error) {
                    status = error.status();
                } catch (...) {
                    status = polyglue::Status::InternalError;
                }
            });
            // clang-format on
        }

        return static_cast<jint>(status);
    } catch (...) {
        return static_cast<jint>(polyglue::Status::InternalError);
    }
}
