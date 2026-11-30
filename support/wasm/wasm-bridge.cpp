#include <emscripten.h>

#include <polyglue/wasm-values.hpp>

// clang-format off
EM_JS(int, polyglue_wasm_has_host, (), {
    return typeof Module["polyglueDispatch"] === "function" && typeof Module["polyglueDrop"] === "function";
});
// clang-format on

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE std::uint32_t polyglue_wasm_abi() {
    return polyglue_wasm_has_host() ? 2 : 0;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_context_open(std::uint32_t output) {
    if (!wasm::valid(output, sizeof(polyglue_token))) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_token control{};
    const auto status = polyglue_context_open(&control);

    if (status == POLYGLUE_OK) {
        wasm::write_token(output, control);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_context_close(std::uint64_t origin_low, std::uint64_t origin_high, std::uint64_t context, std::uint64_t ticket) {
    const polyglue_token control = {{origin_low, origin_high}, context, ticket};
    const auto status = polyglue_context_close(control);
    return status == POLYGLUE_OK ? polyglue_context_release(control) : status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_provider_release(std::uint64_t origin_low, std::uint64_t origin_high, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_provider_release({{origin_low, origin_high}, context, ticket});
}
