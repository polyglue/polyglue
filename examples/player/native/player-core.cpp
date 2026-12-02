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

polyglue_status PlayerCore::deviceNameIs(const std::string& expected) {
    try {
        return polyglue::ServiceRegistry::get<DeviceName>()->name() == expected ? POLYGLUE_OK : POLYGLUE_INVALID_STATE;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

polyglue_status PlayerCore::recorderFailure(const std::string& explanation) {
    try {
        polyglue::ServiceRegistry::get<Recorder>()->start();
        return POLYGLUE_INVALID_STATE;
    } catch (const polyglue::RuntimeError& error) {
        return error.details().message().find(explanation) == std::string::npos ? POLYGLUE_INVALID_STATE : polyglue::StatusCode::code(error.status());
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

extern "C" polyglue_status player_core_device_name_is(const char* expected) {
    return expected == nullptr ? POLYGLUE_INVALID_ARGUMENT : player::example::PlayerCore::deviceNameIs(expected);
}

extern "C" polyglue_status player_core_recorder_failure(const char* explanation) {
    return explanation == nullptr ? POLYGLUE_INVALID_ARGUMENT : player::example::PlayerCore::recorderFailure(explanation);
}
