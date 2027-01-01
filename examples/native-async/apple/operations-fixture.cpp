#include <async-example/OperationsFixture.hpp>

#include "../../apple/fixture-status.hpp"
#include "../managed-fixture.h"

using polyglue::example::FixtureStatus;

void app::async_example::OperationsFixture::setSensor() {
    FixtureStatus::require(polyglue_async_fixture_set_sensor());
}

void app::async_example::OperationsFixture::setMessages() {
    FixtureStatus::require(polyglue_async_fixture_set_messages());
}

bool app::async_example::OperationsFixture::echoPending() {
    return polyglue_async_fixture_echo_pending() != 0;
}

void app::async_example::OperationsFixture::finishEcho() {
    FixtureStatus::require(polyglue_async_fixture_finish_echo());
}
