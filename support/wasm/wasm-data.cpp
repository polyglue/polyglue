#include <emscripten.h>
#include <polyglue/data.h>
#include <polyglue/service.h>

#include <cstdint>
#include <cstring>
#include <polyglue/data-lease.hpp>
#include <polyglue/wasm-values.hpp>

namespace wasm = polyglue::wasm;

// The shared buffers JavaScript holds as PolyGlueData. Each one owns a DataRef in the process runtime, so its bytes live in linear memory and never in the JavaScript heap.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_data_allocate(std::uint64_t size, std::uint32_t output) {
    polyglue::abi::Token context{};
    polyglue::abi::Token owner{};

    if (!wasm::Values::valid(output, sizeof(polyglue::abi::Token))) {
        return polyglue::Status::InvalidArgument;
    }

    auto status = polyglue_runtime_context(&context, nullptr);

    if (status == polyglue::Status::Ok) {
        status = polyglue_data_allocate(context, size, &owner, nullptr);
    }

    if (status == polyglue::Status::Ok) {
        wasm::Values::writeToken(output, owner);
    }

    return status;
}

// Copies bytes JavaScript wrote into scratch memory for this call into new shared storage.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_data_copy(std::uint32_t bytes, std::uint32_t size, std::uint32_t output) {
    polyglue::abi::Token context{};
    polyglue::abi::Token owner{};

    if (!wasm::Values::validBytes(bytes, size) || !wasm::Values::valid(output, sizeof(polyglue::abi::Token))) {
        return polyglue::Status::InvalidArgument;
    }

    auto status = polyglue_runtime_context(&context, nullptr);

    if (status == polyglue::Status::Ok) {
        status = polyglue_data_copy(context, polyglue::abi::BytesView{reinterpret_cast<const std::uint8_t*>(bytes), size}, &owner, nullptr);
    }

    if (status == polyglue::Status::Ok) {
        wasm::Values::writeToken(output, owner);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_data_size(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t output) {
    std::uint64_t size = 0;

    if (!wasm::Values::valid(output, sizeof(size))) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_data_size({{originLow, originHigh}, context, ticket}, &size, nullptr);

    if (status == polyglue::Status::Ok) {
        std::memcpy(reinterpret_cast<void*>(output), &size, sizeof(size));
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_data_slice(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint64_t offset, std::uint64_t length, std::uint32_t output) {
    polyglue::abi::Token slice{};

    if (!wasm::Values::valid(output, sizeof(polyglue::abi::Token))) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_data_slice({{originLow, originHigh}, context, ticket}, offset, length, &slice, nullptr);

    if (status == polyglue::Status::Ok) {
        wasm::Values::writeToken(output, slice);
    }

    return status;
}

// Copies the bytes into scratch memory JavaScript sized with the size it read first, under a scoped read lease. A size that changed in between fails instead of truncating.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_data_read(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t target, std::uint32_t capacity) {
    if (!wasm::Values::validBytes(target, capacity)) {
        return polyglue::Status::InvalidArgument;
    }

    // clang-format off
    return polyglue::detail::DataLease::read({{originLow, originHigh}, context, ticket}, [target, capacity](polyglue::abi::BytesView view) noexcept -> polyglue::Status {
        if (view.size != capacity) {
            return polyglue::Status::InvalidArgument;
        }

        if (capacity != 0) {
            std::memcpy(reinterpret_cast<void*>(target), view.data, capacity);
        }

        return polyglue::Status::Ok;
    });
    // clang-format on
}

// Copies bytes JavaScript placed in scratch memory into the shared bytes at an offset under a write lease. Bytes past the end fail instead of being cut.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_data_write(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint64_t offset, std::uint32_t source, std::uint32_t length) {
    if (!wasm::Values::validBytes(source, length)) {
        return polyglue::Status::InvalidArgument;
    }

    // clang-format off
    return polyglue::detail::DataLease::write({{originLow, originHigh}, context, ticket}, [offset, source, length](polyglue::abi::MutableBytesView view) noexcept -> polyglue::Status {
        if (offset > view.size || length > view.size - offset) {
            return polyglue::Status::InvalidArgument;
        }

        if (length != 0) {
            std::memcpy(view.data + offset, reinterpret_cast<const void*>(source), length);
        }

        return polyglue::Status::Ok;
    });
    // clang-format on
}

// A new reference to the same storage, so a JavaScript implementation keeps a DataRef its caller lent, or hands one to its caller.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_data_retain(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket, std::uint32_t output) {
    polyglue::abi::Token retained{};

    if (!wasm::Values::valid(output, sizeof(polyglue::abi::Token))) {
        return polyglue::Status::InvalidArgument;
    }

    const auto status = polyglue_data_retain({{originLow, originHigh}, context, ticket}, &retained, nullptr);

    if (status == polyglue::Status::Ok) {
        wasm::Values::writeToken(output, retained);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_data_release(std::uint64_t originLow, std::uint64_t originHigh, std::uint64_t context, std::uint64_t ticket) {
    return polyglue_data_release({{originLow, originHigh}, context, ticket}, nullptr);
}

// Writes the copies the runtime made since the process started and their total size in bytes.
extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_data_copy_count(std::uint32_t output) {
    std::uint64_t counts[2] = {};

    if (!wasm::Values::valid(output, sizeof(counts))) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue_data_copy_count(&counts[0], &counts[1]);
    std::memcpy(reinterpret_cast<void*>(output), counts, sizeof(counts));
    return polyglue::Status::Ok;
}
