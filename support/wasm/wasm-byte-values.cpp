#include <emscripten.h>

#include <cstring>
#include <limits>
#include <new>
#include <polyglue/wasm-byte-values.hpp>
#include <polyglue/wasm-values.hpp>
#include <unordered_map>
#include <utility>

namespace polyglue::wasm {
std::unordered_map<std::uint32_t, ByteValueScope::Entry> ByteValueScope::slots;
std::uint64_t ByteValueScope::nextHandle = 1;

std::uint32_t ByteValueScope::publish(Entry entry) noexcept {
    if (nextHandle > std::numeric_limits<std::uint32_t>::max()) {
        return 0;
    }

    const auto handle = static_cast<std::uint32_t>(nextHandle++);

    try {
        slots.emplace(handle, std::move(entry));
        return handle;
    } catch (const std::bad_alloc&) {
        return 0;
    }
}

std::uint32_t ByteValueScope::lend(const detail::ByteValues* data, detail::ByteValues* writable) noexcept {
    return data == nullptr ? 0 : publish({data, writable, nullptr});
}

ByteValueScope::ByteValueScope(const detail::ByteValues* input, detail::ByteValues* output) noexcept
    : storedInput(lend(input, nullptr)), storedOutput(lend(output, output)), storedReady((input == nullptr || storedInput != 0) && (output == nullptr || storedOutput != 0)) {}

ByteValueScope::~ByteValueScope() {
    slots.erase(storedInput);
    slots.erase(storedOutput);
}

std::uint32_t ByteValueScope::create(std::uint32_t count) noexcept {
    try {
        std::shared_ptr<detail::ByteValues> owned = detail::ByteValues::create(count);
        auto* data = owned.get();
        return owned ? publish({data, data, std::move(owned)}) : 0;
    } catch (const std::bad_alloc&) {
        return 0;
    }
}

Status ByteValueScope::release(std::uint32_t handle) noexcept {
    const auto found = slots.find(handle);

    if (found == slots.end() || !found->second.owned) {
        return Status::StaleHandle;
    }

    slots.erase(found);
    return Status::Ok;
}

std::shared_ptr<detail::ByteValues> ByteValueScope::owning(std::uint32_t handle) noexcept {
    const auto found = slots.find(handle);
    return found == slots.end() ? nullptr : found->second.owned;
}

const detail::ByteValues* ByteValueScope::readable(std::uint32_t handle) noexcept {
    const auto found = slots.find(handle);
    return found == slots.end() ? nullptr : found->second.readable;
}

detail::ByteValues* ByteValueScope::writable(std::uint32_t handle) noexcept {
    const auto found = slots.find(handle);
    return found == slots.end() ? nullptr : found->second.writable;
}

}  // namespace polyglue::wasm

namespace wasm = polyglue::wasm;

extern "C" EMSCRIPTEN_KEEPALIVE std::uint32_t polyglue_wasm_values_create(std::uint32_t count) {
    return wasm::ByteValueScope::create(count);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_values_release(std::uint32_t handle) {
    return wasm::ByteValueScope::release(handle);
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_values_allocate(std::uint32_t handle, std::uint32_t index, std::uint32_t size, std::uint32_t output) {
    auto* values = wasm::ByteValueScope::writable(handle);

    if (values == nullptr || !wasm::Values::valid(output, 8)) {
        return polyglue::Status::InvalidArgument;
    }

    polyglue::abi::BytesView view{};
    const auto status = values->allocate(index, size, view);

    if (status == polyglue::Status::Ok) {
        wasm::Values::writeView(output, view);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_values_read(std::uint32_t handle, std::uint32_t index, std::uint32_t output) {
    const auto* values = wasm::ByteValueScope::readable(handle);

    if (values == nullptr || !values->has(index) || !wasm::Values::valid(output, 8)) {
        return polyglue::Status::InvalidDescriptor;
    }

    wasm::Values::writeView(output, values->view(index));
    return polyglue::Status::Ok;
}
