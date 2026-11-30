#include <emscripten.h>
#include <emscripten/heap.h>

#include <polyglue/wasm-values.hpp>

#include "arithmetic-providers.h"

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_bind(std::uint32_t input, std::uint32_t output) {
    polyglue_token control{};

    if (!wasm::valid(output, sizeof(polyglue_token)) || !wasm::read_token(input, control)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = bind_arithmetic_provider(control, &owner);

    if (status == POLYGLUE_OK) {
        wasm::write_token(output, owner);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_check_host(std::uint32_t input) {
    polyglue_token owner{};

    if (!wasm::read_token(input, owner)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return verify_arithmetic_provider(owner);
}

extern "C" EMSCRIPTEN_KEEPALIVE int polyglue_fixture_grow() {
    return emscripten_resize_heap(emscripten_get_heap_size() + 65536);
}
