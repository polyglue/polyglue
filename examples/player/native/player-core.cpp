#include "player-core.hpp"

#include <memory>
#include <player/DeviceName.hpp>
#include <player/Recorder.hpp>
#include <polyglue/service-registry.hpp>

#include "player-core.h"
#include "silent-player.hpp"

namespace player::example {

polyglue::Status PlayerCore::start() {
    try {
        polyglue::ServiceRegistry::set<MediaPlayer>(std::make_shared<SilentPlayer>(180));
        return polyglue::Status::Ok;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    }
}

polyglue::Status PlayerCore::play(const std::string& url) {
    try {
        const auto player = polyglue::ServiceRegistry::get<MediaPlayer>();
        player->load(url);
        player->play();
        return polyglue::Status::Ok;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    }
}

polyglue::Status PlayerCore::position(double& seconds) {
    try {
        seconds = polyglue::ServiceRegistry::get<MediaPlayer>()->status().position;
        return polyglue::Status::Ok;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    }
}

polyglue::Status PlayerCore::deviceNameIs(const std::string& expected) {
    try {
        return polyglue::ServiceRegistry::get<DeviceName>()->name() == expected ? polyglue::Status::Ok : polyglue::Status::InvalidState;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    }
}

polyglue::Status PlayerCore::recorderFailure(const std::string& explanation) {
    try {
        polyglue::ServiceRegistry::get<Recorder>()->start();
        return polyglue::Status::InvalidState;
    } catch (const polyglue::RuntimeError& error) {
        return error.details().message().find(explanation) == std::string::npos ? polyglue::Status::InvalidState : error.status();
    }
}

}  // namespace player::example

extern "C" polyglue_status player_core_start(void) {
    return player::example::PlayerCore::start();
}

extern "C" polyglue_status player_core_play(const char* url) {
    return url == nullptr ? polyglue::Status::InvalidArgument : player::example::PlayerCore::play(url);
}

extern "C" polyglue_status player_core_position(double* position) {
    return position == nullptr ? polyglue::Status::InvalidArgument : player::example::PlayerCore::position(*position);
}

extern "C" polyglue_status player_core_device_name_is(const char* expected) {
    return expected == nullptr ? polyglue::Status::InvalidArgument : player::example::PlayerCore::deviceNameIs(expected);
}

extern "C" polyglue_status player_core_recorder_failure(const char* explanation) {
    return explanation == nullptr ? polyglue::Status::InvalidArgument : player::example::PlayerCore::recorderFailure(explanation);
}
