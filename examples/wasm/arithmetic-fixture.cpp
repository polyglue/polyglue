#include <emscripten.h>
#include <emscripten/heap.h>

#include "arithmetic-providers.hpp"

extern "C" EMSCRIPTEN_KEEPALIVE int polyglue_fixture_grow() {
    return emscripten_resize_heap(emscripten_get_heap_size() + 65536);
}

// C++ sets its own probe as the service, as a C++ core does at startup.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_service_set_native() {
    return arithmetic::ArithmeticProviders::setService();
}

// C++ calls whichever probe is the current service, here a JavaScript implementation.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_service_verify() {
    return arithmetic::ArithmeticProviders::verifyService();
}
