#include <emscripten.h>

#include <polyglue/wasm-values.hpp>

#include "modes-interop.h"

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_bind(std::uint32_t input, std::uint32_t output) {
    polyglue_token control{};

    if (!wasm::Values::valid(output, sizeof(polyglue_token)) || !wasm::Values::readToken(input, control)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token owner{};
    const auto status = bind_cpp_configuration(control, &owner);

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

    return verify_foreign_configuration(owner);
}
