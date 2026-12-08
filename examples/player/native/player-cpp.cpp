#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <source_location>

#include "player-core.h"
#include "silent-player.hpp"

namespace player::example {

// The C++ core sets its player, controls it and watches it, then another layer replaces it.
class PlayerExample {
   public:
    static void run() {
        check(player_core_start() == polyglue::Status::Ok);

        const auto player = polyglue::ServiceRegistry::get<MediaPlayer>();
        std::atomic<int> signals{0};
        auto observation = polyglue::ServiceRegistry::observe<MediaPlayer>([&signals] { signals.fetch_add(1); });

        player->load("file:///music/song.mp3");
        player->setVolume(0.5f);
        player->play();
        player->seek(42);
        auto status = player->status();
        check(status.url == "file:///music/song.mp3" && status.playing && status.position >= 42 && status.length == 180 && status.volume == 0.5f);
        check(signals.load() == 4);

        player->pause();
        check(!player->status().playing && signals.load() == 5);

        // Another layer sets its own player, and every caller reaches it from the next call on.
        polyglue::ServiceRegistry::set<MediaPlayer>(std::make_shared<SilentPlayer>(60));
        check(signals.load() == 6 && !player->status().url);
        check(player_core_play("file:///music/other.mp3") == polyglue::Status::Ok);
        status = player->status();
        check(status.playing && status.length == 60);

        double position = -1;
        check(player_core_position(&position) == polyglue::Status::Ok && position >= 0);

        polyglue::ServiceRegistry::clear<MediaPlayer>();
        check(failure([&player] { player->status(); }) == polyglue::Status::MissingService);
        observation.close();
        std::puts("C++ media player passed");
    }

   private:
    static void check(bool condition, std::source_location location = std::source_location::current()) {
        if (!condition) {
            std::fprintf(stderr, "Check failed at line %u\n", static_cast<unsigned>(location.line()));
            std::abort();
        }
    }

    static polyglue::Status failure(auto&& action) {
        try {
            action();
        } catch (const polyglue::RuntimeError& error) {
            return error.status();
        }

        return polyglue::Status::Ok;
    }
};

}  // namespace player::example

int main() {
    player::example::PlayerExample::run();
    return 0;
}
