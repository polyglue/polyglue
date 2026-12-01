#include <emscripten.h>

#include <memory>
#include <polyglue/wasm-provider.hpp>
#include <polyglue/wasm-services.hpp>

// clang-format off
EM_JS(std::uint32_t, polyglue_wasm_dispatch, (std::uint32_t key, std::uint32_t operation, const std::uint64_t* input, std::uint32_t width, std::uint32_t inputValues, std::uint64_t* output, std::uint32_t resultWidth, std::uint32_t outputValues, polyglue_error_details** details), {
    return Module["polyglueDispatch"](key >>> 0, operation >>> 0, input >>> 0, width >>> 0, inputValues >>> 0, output >>> 0, resultWidth >>> 0, outputValues >>> 0, details >>> 0);
});

EM_JS(void, polyglue_wasm_drop, (std::uint32_t key), {
    Module["polyglueDrop"](key >>> 0);
});

EM_JS(void, polyglue_wasm_signal, (std::uint32_t key), {
    Module["polyglueSignal"](key >>> 0);
});
// clang-format on

namespace polyglue::wasm {

void POLYGLUE_CALL ServiceSignal::dispatch(void* data) noexcept {
    polyglue_wasm_signal(static_cast<const ServiceSignal*>(data)->storedKey);
}

void POLYGLUE_CALL Provider::destroy(void* cookie) noexcept {
    auto* provider = static_cast<Provider*>(cookie);
    polyglue_wasm_drop(provider->storedKey);
    delete provider;
}

// A JavaScript implementation reports its failure without an operation name, so this call names it.
polyglue_status Provider::call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues, polyglue_error_details** details, std::string_view operationName) const noexcept {
    const ByteValueScope values(inputValues, outputValues);

    if (!values.ready()) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    polyglue_error_details* reported = nullptr;
    const auto status = polyglue_wasm_dispatch(storedKey, operation, input.data(), input.size(), values.input(), output.data(), output.size(), values.output(), &reported);
    const std::unique_ptr<polyglue_error_details, decltype(&polyglue_error_details_destroy)> owned(reported, polyglue_error_details_destroy);

    if (status != POLYGLUE_OK && owned) {
        const auto reportedOperation = polyglue_error_details_operation(owned.get());
        const auto reportedPhase = polyglue_error_details_phase(owned.get());
        const auto name = reportedOperation.size != 0 ? reportedOperation : polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(operationName.data()), operationName.size()};
        const auto phase = reportedPhase.size != 0 ? reportedPhase : polyglue_error_text("provider");
        polyglue_error_details_publish(details, status, name, phase, polyglue_error_details_message(owned.get()));
    }

    return status;
}

}  // namespace polyglue::wasm
