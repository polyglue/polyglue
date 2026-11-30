#include "audio-fixture.h"

#include "polyglue-native.hpp"

namespace {

template <typename Invoke>
polyglue_status playbackCall(polyglue_token owner, Invoke invoke) noexcept {
    try {
        const auto player = playback::AudioPlayer::connect(owner);
        invoke(*player).get();
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

}  // namespace

extern "C" polyglue_status polyglue_audio_play(polyglue_token owner, const char* url) {
    if (url == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return playbackCall(owner, [url](auto& player) { return player.play(url); });
}

extern "C" polyglue_status polyglue_audio_pause(polyglue_token owner) {
    return playbackCall(owner, [](auto& player) { return player.pause(); });
}
