#include <emscripten.h>

#include <limits>

#include "player-core.h"

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status player_fixture_start() {
    return player_core_start();
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status player_fixture_play(const char* url) {
    return player_core_play(url);
}

extern "C" EMSCRIPTEN_KEEPALIVE double player_fixture_position() {
    double position = 0;
    return player_core_position(&position) == POLYGLUE_OK ? position : std::numeric_limits<double>::quiet_NaN();
}
