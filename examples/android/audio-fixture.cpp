#include <thread>

#include <polyglue/jni-values.hpp>

#include "polyglue-native.hpp"

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AudioChecks_verifyPlayback(JNIEnv* env, jobject, jlongArray context_words, jlongArray owner_words, jbyteArray path_bytes) {
    polyglue_token context{};
    polyglue_token owner{};

    if (!polyglue::jni::read_token(env, context_words, context) || !polyglue::jni::read_token(env, owner_words, owner) || path_bytes == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    try {
        std::string path(static_cast<std::size_t>(env->GetArrayLength(path_bytes)), '\0');
        env->GetByteArrayRegion(path_bytes, 0, static_cast<jsize>(path.size()), reinterpret_cast<jbyte*>(path.data()));

        if (env->ExceptionCheck()) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        polyglue_status status = POLYGLUE_INTERNAL_ERROR;

        {
            const std::jthread consumer([&] {
                try {
                    const auto player = playback::AudioPlayer::connect(context, owner);
                    player->play(std::move(path)).get();
                    player->pause().get();
                    status = POLYGLUE_OK;
                } catch (const polyglue::RuntimeError& error) {
                    status = error.status();
                } catch (...) {
                    status = POLYGLUE_INTERNAL_ERROR;
                }
            });
        }

        return polyglue::jni::status_word(status);
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" JNIEXPORT jint JNICALL Java_polyglue_example_AudioChecks_releaseNative(JNIEnv* env, jobject, jlongArray owner_words) {
    polyglue_token owner{};

    if (!polyglue::jni::read_token(env, owner_words, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue::jni::status_word(polyglue_provider_release(owner));
}
