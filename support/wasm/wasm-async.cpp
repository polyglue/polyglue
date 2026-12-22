#include <emscripten.h>
#include <polyglue/async.h>

#include <new>
#include <polyglue/wasm-async.hpp>

// clang-format off
EM_JS(void, polyglue_wasm_settle, (std::uint32_t key), {
    Module["polyglueSettle"](key >>> 0);
});
// clang-format on

namespace polyglue::wasm {

Status AsyncWatch::start(abi::Token operation, std::uint32_t pending, std::uint32_t key) noexcept {
    if (key == 0) {
        (void)polyglue_async_operation_release(operation, nullptr);
        return Status::InvalidArgument;
    }

    auto* watch = new (std::nothrow) AsyncWatch(key);

    if (watch == nullptr) {
        (void)polyglue_async_operation_release(operation, nullptr);
        return Status::ResourceExhausted;
    }

    Values::writeToken(pending, operation);
    abi::Notification notification{watch, AsyncWatch::notify, AsyncWatch::destroy};
    const auto status = static_cast<Status>(polyglue_async_watch(operation, &notification, nullptr));

    if (status != Status::Ok) {
        delete watch;
        (void)polyglue_async_operation_release(operation, nullptr);
    }

    return status;
}

void POLYGLUE_CALL AsyncWatch::destroy(void* data) noexcept {
    const auto* watch = static_cast<AsyncWatch*>(data);
    const auto key = watch->storedKey;
    delete watch;
    polyglue_wasm_settle(key);
}

}  // namespace polyglue::wasm

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_async_release(std::uint32_t operation) {
    polyglue::abi::Token token{};
    return polyglue::wasm::Values::readToken(operation, token) ? polyglue_async_operation_release(token, nullptr) : polyglue::Status::InvalidArgument;
}

// A JavaScript caller cancels an operation it started through a cancellable start. Its promise still settles once.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_async_cancel(std::uint32_t operation) {
    polyglue::abi::Token token{};
    return polyglue::wasm::Values::readToken(operation, token) ? polyglue_async_cancel(token, nullptr) : polyglue::Status::InvalidArgument;
}

// A JavaScript implementation asks whether its caller cancelled before it starts the work.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_execution_cancelled(std::uint32_t execution, std::uint32_t output) {
    polyglue::abi::Token token{};
    std::uint8_t cancelled = 0;

    if (!polyglue::wasm::Values::readToken(execution, token) || !polyglue::wasm::Values::valid(output, sizeof(std::uint64_t))) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_async_execution_cancelled(token, &cancelled, nullptr);
    *reinterpret_cast<std::uint8_t*>(output) = cancelled;
    return status;
}
