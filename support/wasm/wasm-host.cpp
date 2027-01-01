#include <emscripten.h>
#include <polyglue/async.h>
#include <polyglue/stream.h>
#include <polyglue/wire.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <polyglue/wasm/access.hpp>
#include <polyglue/wasm/host.hpp>
#include <polyglue/wasm/signal.hpp>

namespace abi = polyglue::abi;

// The structs that the scripts of the support read and write in linear memory.
static_assert(sizeof(abi::Token) == 32 && sizeof(abi::BytesView) == 16 && sizeof(abi::Completion) == 72 && sizeof(abi::ServiceKey) == 56);
static_assert(sizeof(abi::WireCall) == 104 && offsetof(abi::WireCall, arguments) == 32 && offsetof(abi::WireCall, result) == 48 && offsetof(abi::WireCall, owner) == 64 && offsetof(abi::WireCall, details) == 96);
static_assert(sizeof(abi::WireObject) == 80 && offsetof(abi::WireObject, object) == 4 && offsetof(abi::WireObject, attachment) == 8 && offsetof(abi::WireObject, owner) == 40 && offsetof(abi::WireObject, details) == 72);
static_assert(offsetof(abi::WireRequest, method) == 4 && offsetof(abi::WireRequest, arguments) == 8 && offsetof(abi::WireRequest, reply) == 24 && offsetof(abi::WireRequest, completion) == 32 && offsetof(abi::WireRequest, details) == 104);
static_assert(offsetof(abi::ServiceKey, contract) == 16 && offsetof(abi::ServiceKey, tableSize) == 48);

// clang-format off
EM_JS(abi::Status, polyglue_wasm_call, (abi::WireRequest* request), {
    return Module["polyglueHost"].call(request >>> 0);
});

EM_JS(void, polyglue_wasm_drop, (void* object), {
    Module["polyglueHost"].drop(object >>> 0);
});

EM_JS(abi::Status, polyglue_wasm_create, (void* host, const abi::BytesView* identity, const abi::BytesView* implementation, abi::ErrorDetails** details), {
    return Module["polyglueHost"].create(host >>> 0, identity >>> 0, implementation >>> 0, details >>> 0);
});

EM_JS(void, polyglue_wasm_signal, (const void* host, std::uint32_t key, bool ready), {
    Module["polyglueHost"].signal(host >>> 0, key >>> 0, ready !== 0);
});

EM_JS(void, polyglue_wasm_open, (const void* host, std::uint32_t key, const std::uint8_t* data, std::uint32_t size), {
    Module["polyglueHost"].open(host >>> 0, key >>> 0, data >>> 0, size >>> 0);
});
// clang-format on

namespace polyglue::wasm {

abi::Status POLYGLUE_CALL Host::callObject(abi::WireRequest* request) noexcept { return polyglue_wasm_call(request); }

void POLYGLUE_CALL Host::dropObject(void* object) noexcept { polyglue_wasm_drop(object); }

abi::Status POLYGLUE_CALL Host::create(void* host, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) noexcept {
    return polyglue_wasm_create(host, &key.identity, &implementation, details);
}

void POLYGLUE_CALL Signal::destroy(void* data) noexcept {
    const std::unique_ptr<Signal> signal(static_cast<Signal*>(data));
    polyglue_wasm_signal(signal->storedHost, signal->storedKey, signal->storedReady);
}

abi::Status Access::open(abi::Token data, bool writable, const abi::WireHost* host, std::uint32_t key, abi::ErrorDetails** details) noexcept {
    Access access;
    access.host = host;
    access.key = key;
    return writable ? polyglue_data_write(data, Access::write, &access, details) : polyglue_data_read(data, Access::read, &access, details);
}

abi::Status POLYGLUE_CALL Access::read(void* cookie, abi::BytesView view) noexcept {
    const auto& access = *static_cast<const Access*>(cookie);
    polyglue_wasm_open(access.host, access.key, view.data, static_cast<std::uint32_t>(view.size));
    return Status::Ok;
}

abi::Status POLYGLUE_CALL Access::write(void* cookie, abi::MutableBytesView view) noexcept {
    const auto& access = *static_cast<const Access*>(cookie);
    polyglue_wasm_open(access.host, access.key, view.data, static_cast<std::uint32_t>(view.size));
    return Status::Ok;
}

}  // namespace polyglue::wasm

using polyglue::wasm::Host;

extern "C" {

// The version of the functions and structs that the scripts of the support use.
POLYGLUE_WIRE_API std::uint32_t polyglue_wasm_version() { return 10; }

// Opens the host of a program of the page, which creates the classes of its language from then on.
POLYGLUE_WIRE_API abi::Status polyglue_wasm_host(std::uint32_t language, const abi::WireHost** output, abi::ErrorDetails** details) {
    std::unique_ptr<Host> host(new (std::nothrow) Host);

    if (!host) {
        return polyglue::Status::ResourceExhausted;
    }

    const auto status = polyglue_service_bind_creator(language, static_cast<abi::WireHost*>(host.get()), Host::create, details);

    if (status == polyglue::Status::Ok) {
        *output = host.release();
    }

    return status;
}

POLYGLUE_WIRE_API abi::Status polyglue_wasm_attachment(abi::WireHost* host, abi::Token* attachment) { return static_cast<Host*>(host)->attachment().scope(nullptr, *attachment); }

// The page has one thread, so waiting would keep native code from releasing what it still holds. A pending close answers at once.
POLYGLUE_WIRE_API abi::Status polyglue_wasm_close(abi::WireHost* host) { return static_cast<Host*>(host)->attachment().close(0); }

// Watches an operation (0), a subscription (1), the demand on a producer (2), the departure of its reader (3) or the cancellation of a completion (4).
POLYGLUE_WIRE_API abi::Status polyglue_wasm_watch(const abi::WireHost* host, std::uint32_t key, std::uint32_t kind, const void* watched, abi::ErrorDetails** details) {
    std::unique_ptr<polyglue::wasm::Signal> signal(new (std::nothrow) polyglue::wasm::Signal(host, key));

    if (!signal) {
        return polyglue::Status::ResourceExhausted;
    }

    auto notification = signal->notification();
    const auto& token = *static_cast<const abi::Token*>(watched);
    abi::Status status = polyglue::Status::InvalidArgument;

    switch (kind) {
        case 0:
            status = polyglue_async_watch(token, &notification, details);
            break;
        case 1:
            status = polyglue_stream_watch(token, &notification, details);
            break;
        case 2:
            status = polyglue_stream_producer_watch(token, &notification, details);
            break;
        case 3:
            status = polyglue_stream_producer_cancel_watch(token, &notification, details);
            break;
        case 4:
            status = polyglue_async_on_cancel(*static_cast<const abi::Completion*>(watched), &notification, details);
            break;
    }

    // The runtime empties the notification it took over.
    if (notification.data == nullptr) {
        (void)signal.release();
    }

    return status;
}

// Opens the shared bytes of a DataRef for one function of the page.
POLYGLUE_WIRE_API abi::Status polyglue_wasm_access(const abi::WireHost* host, std::uint32_t key, const abi::Token* data, std::uint32_t writable, abi::ErrorDetails** details) {
    return polyglue::wasm::Access::open(*data, writable != 0, host, key, details);
}
}
