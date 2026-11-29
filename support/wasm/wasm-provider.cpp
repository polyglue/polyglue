#include <emscripten.h>

#include <polyglue/wasm-provider.hpp>

// clang-format off
EM_JS(std::uint32_t, pg_wasm_dispatch, (std::uint32_t key, std::uint32_t operation, const std::uint64_t* input, std::uint32_t width, std::uint32_t input_values, std::uint64_t* output, std::uint32_t result_width, std::uint32_t output_values), {
    return Module["polyglueDispatch"](key >>> 0, operation >>> 0, input >>> 0, width >>> 0, input_values >>> 0, output >>> 0, result_width >>> 0, output_values >>> 0);
});

EM_JS(void, pg_wasm_drop, (std::uint32_t key), {
    Module["polyglueDrop"](key >>> 0);
});
// clang-format on

namespace polyglue::wasm {

void PG_CALL Provider::destroy(void* cookie) noexcept {
    auto* provider = static_cast<Provider*>(cookie);
    pg_wasm_drop(provider->key_);
    delete provider;
}

pg_status Provider::call(std::uint32_t operation, std::span<const std::uint64_t> input, std::span<std::uint64_t> output, const ByteValues* input_values, ByteValues* output_values) const noexcept {
    const ByteValueScope values(input_values, output_values);

    if (!values.ready()) {
        return PG_RESOURCE_EXHAUSTED;
    }

    return pg_wasm_dispatch(key_, operation, input.data(), input.size(), values.input(), output.data(), output.size(), values.output());
}

}  // namespace polyglue::wasm
