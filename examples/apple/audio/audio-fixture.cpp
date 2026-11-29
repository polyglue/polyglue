#include "audio-fixture.h"
#include "polyglue-native.hpp"

namespace {

template <typename Invoke>
pg_status playback_call(pg_token context, pg_token owner, Invoke invoke) noexcept {
    try {
        const auto player = playback::AudioPlayer::connect(context, owner);
        invoke(*player).get();
        return PG_OK;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}

}

extern "C" pg_status pg_audio_play(pg_token context, pg_token owner, const char* url) {
    if (url == nullptr) {
        return PG_INVALID_ARGUMENT;
    }

    return playback_call(context, owner, [url](auto& player) { return player.play(url); });
}

extern "C" pg_status pg_audio_pause(pg_token context, pg_token owner) {
    return playback_call(context, owner, [](auto& player) { return player.pause(); });
}
