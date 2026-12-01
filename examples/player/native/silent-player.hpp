#ifndef PLAYER_SILENT_PLAYER_HPP
#define PLAYER_SILENT_PLAYER_HPP

#include <algorithm>
#include <chrono>
#include <mutex>
#include <optional>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

#include "polyglue-native.hpp"

namespace player::example {

// Keeps time like a real player without producing sound, so the C++ core always has a working player. Other languages call it from their threads, so a mutex guards every field.
class SilentPlayer final : public MediaPlayer {
   public:
    explicit SilentPlayer(double mediaLength) : mediaLength(mediaLength) {}

    void load(std::string url) override {
        {
            const std::lock_guard lock(mutex);
            loadedUrl = std::move(url);
            playing = false;
            position = 0;
        }

        changed();
    }

    void play() override {
        {
            const std::lock_guard lock(mutex);

            if (!loadedUrl) {
                throw polyglue::RuntimeError(polyglue::Status::InvalidState);
            }

            playing = true;
            startedAt = Clock::now();
        }

        changed();
    }

    void pause() override {
        {
            const std::lock_guard lock(mutex);
            position = currentPosition();
            playing = false;
        }

        changed();
    }

    void seek(double target) override {
        {
            const std::lock_guard lock(mutex);
            position = std::clamp(target, 0.0, mediaLength);
            startedAt = Clock::now();
        }

        changed();
    }

    void setVolume(float level) override {
        {
            const std::lock_guard lock(mutex);
            volume = std::clamp(level, 0.0f, 1.0f);
        }

        changed();
    }

    PlayerStatus status() override {
        const std::lock_guard lock(mutex);
        return {loadedUrl, playing, currentPosition(), loadedUrl ? mediaLength : 0.0, volume};
    }

   private:
    using Clock = std::chrono::steady_clock;

    // Observers read the new values through status(), outside this player's lock.
    static void changed() { polyglue::ServiceRegistry::notify<MediaPlayer>(); }

    double currentPosition() const {
        if (!playing) {
            return position;
        }

        const std::chrono::duration<double> elapsed = Clock::now() - startedAt;
        return std::min(position + elapsed.count(), mediaLength);
    }

    const double mediaLength;
    std::mutex mutex;
    std::optional<std::string> loadedUrl;
    bool playing = false;
    double position = 0;
    float volume = 1;
    Clock::time_point startedAt;
};

}  // namespace player::example

#endif
