#include <emscripten.h>
#include <emscripten/heap.h>

#include <polyglue/wasm-values.hpp>

#include "arithmetic-providers.hpp"

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_bind(std::uint32_t input, std::uint32_t output) {
    polyglue_token control{};

    if (!wasm::Values::valid(output, sizeof(polyglue_token)) || !wasm::Values::readToken(input, control)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = arithmetic::ArithmeticProviders::bind(control, &owner);

    if (status == POLYGLUE_OK) {
        wasm::Values::writeToken(output, owner);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_check_host(std::uint32_t input) {
    polyglue_token owner{};

    if (!wasm::Values::readToken(input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return arithmetic::ArithmeticProviders::verify(owner);
}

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
