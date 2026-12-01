#include <emscripten.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>

#include <cstdint>
#include <new>
#include <polyglue/wasm-services.hpp>
#include <polyglue/wasm-values.hpp>

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_subscribe(std::uint32_t source, std::uint32_t output) {
    polyglue_token ticket{};
    polyglue_token subscription{};

    if (!wasm::Values::readToken(source, ticket) || !wasm::Values::valid(output, sizeof(polyglue_token))) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    const auto status = polyglue_stream_subscribe(ticket, &subscription);

    if (status == POLYGLUE_OK) {
        wasm::Values::writeToken(output, subscription);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_request(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t count) {
    return polyglue_stream_request({{originLow, originHigh}, context, ticket}, count);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_cancel(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_stream_cancel({{originLow, originHigh}, context, ticket});
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_stream_release({{originLow, originHigh}, context, ticket});
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_end(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t status) {
    return polyglue_stream_end({{originLow, originHigh}, context, ticket}, status);
}

// Creates a stream for a JavaScript producer in the process runtime and writes its producer and source tickets.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_create(std::uint32_t capacity, std::uint32_t producerOutput, std::uint32_t sourceOutput) {
    polyglue_token context{};
    polyglue_token producer{};
    polyglue_token source{};

    if (!wasm::Values::valid(producerOutput, sizeof(polyglue_token)) || !wasm::Values::valid(sourceOutput, sizeof(polyglue_token))) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    auto status = polyglue_runtime_context(&context);

    if (status == POLYGLUE_OK) {
        status = polyglue_stream_create(context, capacity, &producer, &source);
    }

    if (status == POLYGLUE_OK) {
        wasm::Values::writeToken(producerOutput, producer);
        wasm::Values::writeToken(sourceOutput, source);
    }

    return status;
}

// Signals the JavaScript listener under the key once, when the subscription or the producer can make progress. A watch fires at once when it already can.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_watch(std::uint32_t ticket, std::uint32_t key, std::uint32_t producer) {
    polyglue_token watched{};

    if (key == 0 || !wasm::Values::readToken(ticket, watched)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    auto* signal = new (std::nothrow) wasm::ServiceSignal(key);

    if (signal == nullptr) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    polyglue_notification notification{signal, wasm::ServiceSignal::dispatch, wasm::ServiceSignal::destroy};
    const auto status = producer != 0 ? polyglue_stream_producer_watch(watched, &notification) : polyglue_stream_watch(watched, &notification);

    if (status != POLYGLUE_OK) {
        delete signal;
    }

    return status;
}
