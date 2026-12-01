#include "audio-fixture.h"

#include <polyglue/service-registry.hpp>

#include "polyglue-native.hpp"

namespace playback::fixture {

class PlaybackCalls {
   public:
    template <typename Invoke>
    static polyglue_status run(Invoke invoke) noexcept {
        try {
            const auto player = polyglue::ServiceRegistry::get<AudioPlayer>();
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

extern "C" polyglue_status polyglue_audio_play(const char* url) {
    if (url == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return PlaybackCalls::run([url](auto& player) { return player.play(url); });
}

extern "C" polyglue_status polyglue_audio_pause(void) {
    return PlaybackCalls::run([](auto& player) { return player.pause(); });
}
