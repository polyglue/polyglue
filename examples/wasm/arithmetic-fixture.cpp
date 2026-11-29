#include <emscripten.h>
#include <emscripten/heap.h>

#include <polyglue/wasm-values.hpp>

#include "arithmetic-providers.h"

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE pg_status pg_fixture_bind(std::uint32_t input, std::uint32_t output) {
    pg_token control{};

    if (!wasm::valid(output, sizeof(pg_token)) || !wasm::read_token(input, control)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token owner{};
    const auto status = bind_arithmetic_provider(control, &owner);

    if (status == PG_OK) {
        wasm::write_token(output, owner);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE pg_status pg_fixture_check_host(std::uint32_t input) {
    pg_token owner{};

    if (!wasm::read_token(input, owner)) {
        return PG_INVALID_ARGUMENT;
    }

    return verify_arithmetic_provider(owner);
}

extern "C" EMSCRIPTEN_KEEPALIVE int pg_fixture_grow() {
    return emscripten_resize_heap(emscripten_get_heap_size() + 65536);
}
