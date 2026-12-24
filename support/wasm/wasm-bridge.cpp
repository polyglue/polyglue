#include <emscripten.h>
#include <polyglue/error-details.h>
#include <polyglue/service.h>

#include <polyglue/wasm-creation.hpp>
#include <polyglue/wasm-host.hpp>
#include <polyglue/wasm-values.hpp>

// clang-format off
EM_JS(int, polyglue_wasm_has_host, (), {
    return typeof Module["polyglueDispatch"] === "function" && typeof Module["polyglueDrop"] === "function" && typeof Module["polyglueSignal"] === "function" && typeof Module["polyglueSettle"] === "function" && typeof Module["polyglueCreate"] === "function";
});
// clang-format on

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE std::uint32_t polyglue_wasm_abi() {
    return polyglue_wasm_has_host() ? 6 : 0;
}

// The bridge binds the creator once it attached to the instance, so a call that reaches an empty slot before then names PolyGlue.load in its error.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_bind_creators() {
    return polyglue::wasm::Creation::bind();
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_hold(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return wasm::Host::hold({{originLow, originHigh}, context, ticket});
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_close() {
    return wasm::Host::close();
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_provider_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_provider_release({{originLow, originHigh}, context, ticket}, nullptr);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_provider_retain(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, polyglue_token* retained) {
    return retained == nullptr ? polyglue::Status::InvalidArgument : polyglue_provider_retain({{originLow, originHigh}, context, ticket}, retained, nullptr);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_service_observation_close(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_service_observation_close({{originLow, originHigh}, context, ticket}, nullptr);
}

// The address of the operation (0), phase (1) or message (2) text of the details a failed call published.
extern "C" EMSCRIPTEN_KEEPALIVE std::uint32_t polyglue_wasm_error_details_data(const polyglue_error_details* details, std::uint32_t part) {
    const auto view = part == 0 ? polyglue_error_details_operation(details) : part == 1 ? polyglue_error_details_phase(details)
                                                                                        : polyglue_error_details_message(details);
    return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(view.data));
}

extern "C" EMSCRIPTEN_KEEPALIVE std::uint32_t polyglue_wasm_error_details_size(const polyglue_error_details* details, std::uint32_t part) {
    const auto view = part == 0 ? polyglue_error_details_operation(details) : part == 1 ? polyglue_error_details_phase(details)
                                                                                        : polyglue_error_details_message(details);
    return static_cast<std::uint32_t>(view.size);
}

extern "C" EMSCRIPTEN_KEEPALIVE void polyglue_wasm_error_details_destroy(polyglue_error_details* details) {
    polyglue_error_details_destroy(details);
}

// Publishes what a JavaScript implementation reported for its failure into the native caller's details.
extern "C" EMSCRIPTEN_KEEPALIVE void polyglue_wasm_error_details_report(polyglue_error_details** details, polyglue_status status, const std::uint8_t* phase, std::uint32_t phaseSize, const std::uint8_t* message, std::uint32_t messageSize) {
    polyglue_error_details_publish(details, status, polyglue::abi::BytesView{nullptr, 0}, polyglue::abi::BytesView{phase, phaseSize}, polyglue::abi::BytesView{message, messageSize});
}
