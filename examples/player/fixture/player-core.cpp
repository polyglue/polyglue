#include "../native/player-core.h"

#include <player/PlayerCore.hpp>
#include <string>

#include "../../apple/fixture-status.hpp"

using polyglue::example::FixtureStatus;

void player::PlayerCore::start() {
    FixtureStatus::require(player_core_start());
}

void player::PlayerCore::play(std::string url) {
    FixtureStatus::require(player_core_play(url.c_str()));
}

double player::PlayerCore::position() {
    double position = 0;
    FixtureStatus::require(player_core_position(&position));
    return position;
}
