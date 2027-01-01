#include <playback/AudioPlayer.hpp>
#include <playback/PlaybackFixture.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

// The statics call the audio player service from C++, so a failure in the Swift player reaches the Swift caller with its own status.
void playback::PlaybackFixture::play(std::string url) {
    polyglue::ServiceRegistry::get<AudioPlayer>()->play(std::move(url)).get();
}

void playback::PlaybackFixture::pause() {
    polyglue::ServiceRegistry::get<AudioPlayer>()->pause().get();
}
