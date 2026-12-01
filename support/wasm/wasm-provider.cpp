#include <emscripten.h>

#include <polyglue/wasm-provider.hpp>
#include <polyglue/wasm-services.hpp>

// clang-format off
EM_JS(std::uint32_t, polyglue_wasm_dispatch, (std::uint32_t key, std::uint32_t operation, const std::uint64_t* input, std::uint32_t width, std::uint32_t inputValues, std::uint64_t* output, std::uint32_t resultWidth, std::uint32_t outputValues), {
    return Module["polyglueDispatch"](key >>> 0, operation >>> 0, input >>> 0, width >>> 0, inputValues >>> 0, output >>> 0, resultWidth >>> 0, outputValues >>> 0);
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

polyglue_status Provider::call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const detail::ByteValues* inputValues, detail::ByteValues* outputValues) const noexcept {
    const ByteValueScope values(inputValues, outputValues);

    if (!values.ready()) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    return polyglue_wasm_dispatch(storedKey, operation, input.data(), input.size(), values.input(), output.data(), output.size(), values.output());
}

}  // namespace polyglue::wasm
