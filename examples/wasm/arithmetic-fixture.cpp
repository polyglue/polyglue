#include <emscripten.h>
#include <emscripten/heap.h>

#include "arithmetic-providers.hpp"

extern "C" EMSCRIPTEN_KEEPALIVE int polyglue_fixture_grow() {
    return emscripten_resize_heap(emscripten_get_heap_size() + 65536);
}

// C++ sets its own probe as the service, as a C++ core does at startup.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_service_set_native() {
    polyglue_token context{};
    polyglue_token owner{};
    auto status = polyglue_runtime_context(&context);

    if (status == POLYGLUE_OK) {
        status = arithmetic::ArithmeticProviders::bind(context, &owner);
    }

    if (status != POLYGLUE_OK) {
        return status;
    }

    status = polyglue_service_set(polyglue_arithmetic_interface_probe_service_key(), owner);
    const auto released = polyglue_provider_release(owner);
    return status != POLYGLUE_OK ? status : released;
}

// C++ calls whichever probe is the current service, here a JavaScript implementation.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_service_verify() {
    polyglue_token service{};
    const auto found = polyglue_service_get(polyglue_arithmetic_interface_probe_service_key(), &service);

    if (found != POLYGLUE_OK) {
        return found;
    }

    const auto status = arithmetic::ArithmeticProviders::verify(service);
    const auto released = polyglue_provider_release(service);
    return status != POLYGLUE_OK ? status : released;
}
