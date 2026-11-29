#include <emscripten.h>

#include <polyglue/wasm-values.hpp>

// clang-format off
EM_JS(int, pg_wasm_has_host, (), {
    return typeof Module["polyglueDispatch"] === "function" && typeof Module["polyglueDrop"] === "function";
});
// clang-format on

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE std::uint32_t pg_wasm_abi() {
    return pg_wasm_has_host() ? PG_ABI_VERSION : 0;
}

extern "C" EMSCRIPTEN_KEEPALIVE pg_status pg_wasm_context_open(std::uint32_t output) {
    if (!wasm::valid(output, sizeof(pg_token))) {
        return PG_INVALID_ARGUMENT;
    }

    pg_token control{};
    const auto status = pg_context_open(&control);

    if (status == PG_OK) {
        wasm::write_token(output, control);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE pg_status pg_wasm_context_close(std::uint64_t origin_low, std::uint64_t origin_high, std::uint64_t context, std::uint64_t ticket) {
    const pg_token control = {{origin_low, origin_high}, context, ticket};
    const auto status = pg_context_close(control);
    return status == PG_OK ? pg_context_release(control) : status;
}

extern "C" EMSCRIPTEN_KEEPALIVE pg_status pg_wasm_provider_release(std::uint64_t origin_low, std::uint64_t origin_high, std::uint64_t context, std::uint64_t ticket) {
    return pg_provider_release({{origin_low, origin_high}, context, ticket});
}
