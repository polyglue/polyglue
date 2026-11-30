#include <emscripten.h>

#include <polyglue/wasm-byte-values.hpp>
#include <polyglue/wasm-values.hpp>

#include <cstring>
#include <limits>
#include <new>
#include <unordered_map>
#include <utility>

namespace polyglue::wasm {
namespace {

struct Entry {
    const ByteValues* readable;
    ByteValues* writable;
    std::shared_ptr<ByteValues> owned;
};

std::unordered_map<std::uint32_t, Entry> slots;
std::uint64_t next_handle = 1;

std::uint32_t publish(Entry entry) noexcept {
    if (next_handle > std::numeric_limits<std::uint32_t>::max()) {
        return 0;
    }

    const auto handle = static_cast<std::uint32_t>(next_handle++);

    try {
        slots.emplace(handle, std::move(entry));
        return handle;
    } catch (const std::bad_alloc&) {
        return 0;
    }
}

std::uint32_t lend(const ByteValues* data, ByteValues* writable) noexcept {
    return data == nullptr ? 0 : publish({data, writable, nullptr});
}

void write_view(std::uint32_t output, polyglue_bytes_view view) noexcept {
    const std::uint32_t descriptor[] = {static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(view.data)), static_cast<std::uint32_t>(view.size)};
    std::memcpy(reinterpret_cast<void*>(output), descriptor, sizeof(descriptor));
}

}  // namespace

ByteValueScope::ByteValueScope(const ByteValues* input, ByteValues* output) noexcept
    : stored_input(lend(input, nullptr)), stored_output(lend(output, output)), stored_ready((input == nullptr || stored_input != 0) && (output == nullptr || stored_output != 0)) {}

ByteValueScope::~ByteValueScope() {
    slots.erase(stored_input);
    slots.erase(stored_output);
}

std::uint32_t ByteValueScope::create(std::uint32_t count) noexcept {
    try {
        std::shared_ptr<ByteValues> owned = ByteValues::create(count);
        auto* data = owned.get();
        return owned ? publish({data, data, std::move(owned)}) : 0;
    } catch (const std::bad_alloc&) {
        return 0;
    }
}

polyglue_status ByteValueScope::release(std::uint32_t handle) noexcept {
    const auto found = slots.find(handle);

    if (found == slots.end() || !found->second.owned) {
        return POLYGLUE_STALE_HANDLE;
    }

    slots.erase(found);
    return POLYGLUE_OK;
}

std::shared_ptr<ByteValues> ByteValueScope::owning(std::uint32_t handle) noexcept {
    const auto found = slots.find(handle);
    return found == slots.end() ? nullptr : found->second.owned;
}

const ByteValues* ByteValueScope::readable(std::uint32_t handle) noexcept {
    const auto found = slots.find(handle);
    return found == slots.end() ? nullptr : found->second.readable;
}

ByteValues* ByteValueScope::writable(std::uint32_t handle) noexcept {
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

    if (values == nullptr || !wasm::valid(output, 8)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    polyglue_bytes_view view{};
    const auto status = values->allocate(index, size, view);

    if (status == POLYGLUE_OK) {
        wasm::write_view(output, view);
    }

    return status;
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_values_read(std::uint32_t handle, std::uint32_t index, std::uint32_t output) {
    const auto* values = wasm::ByteValueScope::readable(handle);

    if (values == nullptr || !values->has(index) || !wasm::valid(output, 8)) {
        return POLYGLUE_INVALID_DESCRIPTOR;
    }

    wasm::write_view(output, values->view(index));
    return POLYGLUE_OK;
}
