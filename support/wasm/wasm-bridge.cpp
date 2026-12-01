#include <emscripten.h>
#include <polyglue/service.h>

#include <polyglue/wasm-values.hpp>

// clang-format off
EM_JS(int, polyglue_wasm_has_host, (), {
    return typeof Module["polyglueDispatch"] === "function" && typeof Module["polyglueDrop"] === "function" && typeof Module["polyglueSignal"] === "function" && typeof Module["polyglueSettle"] === "function";
});
// clang-format on

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE std::uint32_t polyglue_wasm_abi() {
    return polyglue_wasm_has_host() ? 4 : 0;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_provider_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_provider_release({{originLow, originHigh}, context, ticket});
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_provider_retain(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, polyglue_token* retained) {
    return retained == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_provider_retain({{originLow, originHigh}, context, ticket}, retained);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_service_observation_close(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_service_observation_close({{originLow, originHigh}, context, ticket});
}
