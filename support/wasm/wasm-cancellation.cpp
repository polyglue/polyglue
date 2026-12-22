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
    polyglue::abi::Token context{};
    polyglue::abi::Token source{};
    polyglue::abi::Token token{};

    if (!wasm::Values::valid(sourceOutput, sizeof(polyglue::abi::Token)) || !wasm::Values::valid(tokenOutput, sizeof(polyglue::abi::Token))) {
        return polyglue::Status::InvalidArgument;
    }

    auto status = polyglue_runtime_context(&context, nullptr);

    if (status == polyglue::Status::Ok) {
        status = polyglue_cancel_source_create(context, &source, nullptr);
    }

    if (status == polyglue::Status::Ok) {
        status = polyglue_cancel_source_token(source, &token, nullptr);

        if (status != polyglue::Status::Ok) {
            (void)polyglue_cancel_source_release(source, nullptr);
            return status;
        }
    }

    if (status != polyglue::Status::Ok) {
        return status;
    }

    wasm::Values::writeToken(sourceOutput, source);
    wasm::Values::writeToken(tokenOutput, token);
    return polyglue::Status::Ok;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_source_request(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_cancel_source_request({{originLow, originHigh}, context, ticket}, nullptr);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_source_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_cancel_source_release({{originLow, originHigh}, context, ticket}, nullptr);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_token_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_cancel_token_release({{originLow, originHigh}, context, ticket}, nullptr);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_requested(std::uint32_t token, std::uint32_t output) {
    polyglue::abi::Token observed{};

    if (!wasm::Values::readToken(token, observed) || !wasm::Values::valid(output, 1)) {
        return polyglue::Status::InvalidArgument;
    }

    return polyglue_cancel_token_requested(observed, reinterpret_cast<std::uint8_t*>(static_cast<std::uintptr_t>(output)), nullptr);
}

// Signals the JavaScript listener under the key once the token is cancelled, also when it already was.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_observe(std::uint32_t key, std::uint32_t token, std::uint32_t output) {
    polyglue::abi::Token observed{};

    if (key == 0 || !wasm::Values::readToken(token, observed) || !wasm::Values::valid(output, sizeof(polyglue::abi::Token))) {
        return polyglue::Status::InvalidArgument;
    }

    auto* signal = new (std::nothrow) wasm::ServiceSignal(key);

    if (signal == nullptr) {
        return polyglue::Status::ResourceExhausted;
    }

    polyglue::abi::Notification notification{signal, wasm::ServiceSignal::dispatch, wasm::ServiceSignal::destroy};
    polyglue::abi::Token observer{};
    const auto status = polyglue_cancel_token_subscribe(observed, &notification, &observer, nullptr);

    if (status != polyglue::Status::Ok) {
        delete signal;
        return status;
    }

    wasm::Values::writeToken(output, observer);
    return polyglue::Status::Ok;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_cancel_observer_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_cancel_observer_release({{originLow, originHigh}, context, ticket}, nullptr);
}
