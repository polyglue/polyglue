#include <emscripten/heap.h>

#include "../../apple/fixture-status.hpp"
#include "arithmetic-providers.h"
#include "arithmetic.hpp"

using polyglue::example::FixtureStatus;

bool arithmetic::ArithmeticFixture::grow() {
    return emscripten_resize_heap(emscripten_get_heap_size() + 65536) != 0;
}

void arithmetic::ArithmeticFixture::setNative() {
    FixtureStatus::require(arithmetic_providers_set_service());
}

void arithmetic::ArithmeticFixture::verify() {
    FixtureStatus::require(arithmetic_providers_verify_service());
}
