#include <messages/StoreFixture.hpp>

#include "../../apple/fixture-status.hpp"
#include "../values-interop.h"

using polyglue::example::FixtureStatus;

void messages::StoreFixture::setService() {
    FixtureStatus::require(set_cpp_value_store_service());
}

void messages::StoreFixture::verify() {
    FixtureStatus::require(verify_value_store_service());
}
