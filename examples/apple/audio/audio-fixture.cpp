#include "audio-fixture.h"

#include "polyglue-native.hpp"

namespace playback::fixture {

class PlaybackCalls {
   public:
    template <typename Invoke>
    static polyglue_status run(polyglue_token owner, Invoke invoke) noexcept {
        try {
            const auto player = AudioPlayer::connect(owner);
            invoke(*player).get();
            return POLYGLUE_OK;
        } catch (const polyglue::RuntimeError& error) {
            return polyglue::StatusCode::code(error.status());
        } catch (...) {
            return POLYGLUE_INTERNAL_ERROR;
        }
    }
};

}  // namespace playback::fixture

using playback::fixture::PlaybackCalls;

extern "C" polyglue_status polyglue_audio_play(polyglue_token owner, const char* url) {
    if (url == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return PlaybackCalls::run(owner, [url](auto& player) { return player.play(url); });
}

extern "C" polyglue_status polyglue_audio_pause(polyglue_token owner) {
    return PlaybackCalls::run(owner, [](auto& player) { return player.pause(); });
}
