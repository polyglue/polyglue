#include <emscripten.h>

#include <polyglue/wasm-values.hpp>

#include "modes-interop.h"

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE pg_status pg_fixture_bind(std::uint32_t input, std::uint32_t output) {
    pg_token control{};

    if (!wasm::valid(output, sizeof(pg_token)) || !wasm::read_token(input, control)) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token owner{};
    const auto status = bind_cpp_configuration(control, &owner);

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

    return verify_foreign_configuration(owner);
}
