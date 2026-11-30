#include <limits>
#include <polyglue/dart-attachment.hpp>

#include "player-core.h"

// Dart loads these from the shared library, so each one is exported on every platform.
extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL player_fixture_start() {
    return player_core_start();
}

extern "C" POLYGLUE_DART_EXPORT double POLYGLUE_CALL player_fixture_position() {
    double position = 0;
    return player_core_position(&position) == POLYGLUE_OK ? position : std::numeric_limits<double>::quiet_NaN();
}
