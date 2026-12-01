#include "player-core.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>

#include "player-core.h"
#include "silent-player.hpp"

namespace player::example {

polyglue_status PlayerCore::start() {
    try {
        polyglue::ServiceRegistry::set<MediaPlayer>(std::make_shared<SilentPlayer>(180));
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

polyglue_status PlayerCore::play(const std::string& url) {
    try {
        const auto player = polyglue::ServiceRegistry::get<MediaPlayer>();
        player->load(url);
        player->play();
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

polyglue_status PlayerCore::position(double& seconds) {
    try {
        seconds = polyglue::ServiceRegistry::get<MediaPlayer>()->status().position;
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

}  // namespace player::example

extern "C" polyglue_status player_core_start(void) {
    return player::example::PlayerCore::start();
}

extern "C" polyglue_status player_core_play(const char* url) {
    return url == nullptr ? POLYGLUE_INVALID_ARGUMENT : player::example::PlayerCore::play(url);
}

extern "C" polyglue_status player_core_position(double* position) {
    return position == nullptr ? POLYGLUE_INVALID_ARGUMENT : player::example::PlayerCore::position(*position);
}
