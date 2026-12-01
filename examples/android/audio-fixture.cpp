#include <polyglue/jni-values.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <thread>

#include "polyglue-native.hpp"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AudioChecks_verifyPlayback(JNIEnv* env, jobject, jbyteArray pathBytes) {
    if (pathBytes == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    try {
        std::string path(static_cast<std::size_t>(env->GetArrayLength(pathBytes)), '\0');
        env->GetByteArrayRegion(pathBytes, 0, static_cast<jsize>(path.size()), reinterpret_cast<jbyte*>(path.data()));

        if (env->ExceptionCheck()) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        polyglue_status status = POLYGLUE_INTERNAL_ERROR;

        {
            // clang-format off
            const std::jthread consumer([&] {
                try {
                    const auto player = polyglue::ServiceRegistry::get<playback::AudioPlayer>();
                    player->play(std::move(path)).get();
                    player->pause().get();
                    status = POLYGLUE_OK;
                } catch (const polyglue::RuntimeError& error) {
                    status = polyglue::StatusCode::code(error.status());
                } catch (...) {
                    status = POLYGLUE_INTERNAL_ERROR;
                }
            });
            // clang-format on
        }

        return polyglue::jni::Values::statusWord(status);
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}
