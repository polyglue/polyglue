#include <emscripten.h>
#include <polyglue/cancellation.h>
#include <polyglue/service.h>

#include <cstdint>
#include <new>
#include <polyglue/wasm-services.hpp>
#include <polyglue/wasm-values.hpp>

namespace wasm = polyglue::wasm;

// Creates the cancellation source behind a JavaScript AbortSignal and writes the source and the token a call borrows.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_source_create(std::uint32_t sourceOutput, std::uint32_t tokenOutput) {
    polyglue_token context{};
    polyglue_token source{};
    polyglue_token token{};

    if (!wasm::Values::valid(sourceOutput, sizeof(polyglue_token)) || !wasm::Values::valid(tokenOutput, sizeof(polyglue_token))) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    auto status = polyglue_runtime_context(&context);

    if (status == POLYGLUE_OK) {
        status = polyglue_cancel_source_create(context, &source);
    }

    if (status == POLYGLUE_OK) {
        status = polyglue_cancel_source_token(source, &token);

        if (status != POLYGLUE_OK) {
            (void)polyglue_cancel_source_release(source);
            return status;
        }
    }

    if (status != POLYGLUE_OK) {
        return status;
    }

    wasm::Values::writeToken(sourceOutput, source);
    wasm::Values::writeToken(tokenOutput, token);
    return POLYGLUE_OK;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_source_request(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_cancel_source_request({{originLow, originHigh}, context, ticket});
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_source_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_cancel_source_release({{originLow, originHigh}, context, ticket});
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_token_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_cancel_token_release({{originLow, originHigh}, context, ticket});
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_requested(std::uint32_t token, std::uint32_t output) {
    polyglue_token observed{};

    if (!wasm::Values::readToken(token, observed) || !wasm::Values::valid(output, 1)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    return polyglue_cancel_token_requested(observed, reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(output)));
}

// Signals the JavaScript listener under the key once the token is cancelled, also when it already was.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_observe(std::uint32_t key, std::uint32_t token, std::uint32_t output) {
    polyglue_token observed{};

    if (key == 0 || !wasm::Values::readToken(token, observed) || !wasm::Values::valid(output, sizeof(polyglue_token))) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    auto* signal = new (std::nothrow) wasm::ServiceSignal(key);

    if (signal == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    polyglue_notification notification{signal, wasm::ServiceSignal::dispatch, wasm::ServiceSignal::destroy};
    polyglue_token observer{};
    const auto status = polyglue_cancel_token_subscribe(observed, &notification, &observer);

    if (status != POLYGLUE_OK) {
        delete signal;
        return status;
    }

    wasm::Values::writeToken(output, observer);
    return POLYGLUE_OK;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_observer_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_cancel_observer_release({{originLow, originHigh}, context, ticket});
}
