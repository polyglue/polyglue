#include <polyglue/jni-values.hpp>
#include <thread>

#include "polyglue-native.hpp"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AudioChecks_verifyPlayback(JNIEnv* env, jobject, jlongArray ownerWords, jbyteArray pathBytes) {
    polyglue_token owner{};

    if (!polyglue::jni::Values::readToken(env, ownerWords, owner) || pathBytes == nullptr) {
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
            const std::jthread consumer([&] {
                try {
                    const auto player = playback::AudioPlayer::connect(owner);
                    player->play(std::move(path)).get();
                    player->pause().get();
                    status = POLYGLUE_OK;
                } catch (const polyglue::RuntimeError& error) {
                    status = polyglue::StatusCode::code(error.status());
                } catch (...) {
                    status = POLYGLUE_INTERNAL_ERROR;
                }
            });
        }

        return polyglue::jni::Values::statusWord(status);
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AudioChecks_releaseNative(JNIEnv* env, jobject, jlongArray ownerWords) {
    polyglue_token owner{};

    if (!polyglue::jni::Values::readToken(env, ownerWords, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue::jni::Values::statusWord(polyglue_provider_release(owner));
}
