#include <emscripten.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>

#include <cstdint>
#include <new>
#include <polyglue/wasm-services.hpp>
#include <polyglue/wasm-values.hpp>

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_subscribe(std::uint32_t source, std::uint32_t output) {
    polyglue::abi::Token ticket{};
    polyglue::abi::Token subscription{};

    if (!wasm::Values::readToken(source, ticket) || !wasm::Values::valid(output, sizeof(polyglue::abi::Token))) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_stream_subscribe(ticket, &subscription, nullptr);

    if (status == polyglue::Status::Ok) {
        wasm::Values::writeToken(output, subscription);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_request(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t count) {
    return polyglue_stream_request({{originLow, originHigh}, context, ticket}, count, nullptr);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_cancel(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_stream_cancel({{originLow, originHigh}, context, ticket}, nullptr);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_stream_release({{originLow, originHigh}, context, ticket}, nullptr);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_end(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t status) {
    return polyglue_stream_end({{originLow, originHigh}, context, ticket}, static_cast<polyglue::Status>(status), nullptr);
}

// Creates a stream for a JavaScript producer in the process runtime and writes its producer and source tickets.
// Ends a stream with the details a failed JavaScript producer reported, which this call takes. Without details it ends with the status alone.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_fail(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t status, polyglue_error_details* details) {
    const polyglue::abi::Token producer{{originLow, originHigh}, context, ticket};
    return details == nullptr ? polyglue_stream_end(producer, static_cast<polyglue::Status>(status), nullptr) : polyglue_stream_fail(producer, details, nullptr);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_create(std::uint32_t capacity, std::uint32_t producerOutput, std::uint32_t sourceOutput) {
    polyglue::abi::Token context{};
    polyglue::abi::Token producer{};
    polyglue::abi::Token source{};

    if (!wasm::Values::valid(producerOutput, sizeof(polyglue::abi::Token)) || !wasm::Values::valid(sourceOutput, sizeof(polyglue::abi::Token))) {
        return polyglue::Status::InvalidArgument;
    }

    auto status = polyglue_runtime_context(&context, nullptr);

    if (status == polyglue::Status::Ok) {
        status = polyglue_stream_create(context, capacity, &producer, &source, nullptr);
    }

    if (status == polyglue::Status::Ok) {
        wasm::Values::writeToken(producerOutput, producer);
        wasm::Values::writeToken(sourceOutput, source);
    }

    return status;
}

// Signals the JavaScript listener under the key once, when the subscription or the producer can make progress. A watch fires at once when it already can.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_stream_watch(std::uint32_t ticket, std::uint32_t key, std::uint32_t producer) {
    polyglue::abi::Token watched{};

    if (key == 0 || !wasm::Values::readToken(ticket, watched)) {
        return polyglue::Status::InvalidArgument;
    }

    auto* signal = new (std::nothrow) wasm::ServiceSignal(key);

    if (signal == nullptr) {
        return polyglue::Status::ResourceExhausted;
    }

    polyglue::abi::Notification notification{signal, wasm::ServiceSignal::dispatch, wasm::ServiceSignal::destroy};
    const auto status = producer != 0 ? polyglue_stream_producer_watch(watched, &notification, nullptr) : polyglue_stream_watch(watched, &notification, nullptr);

    if (status != polyglue::Status::Ok) {
        delete signal;
    }

    return status;
}
