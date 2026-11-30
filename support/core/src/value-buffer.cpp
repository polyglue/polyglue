#include "value-buffer.hpp"

#include <cstddef>
#include <new>
#include <utility>

namespace polyglue {

ValueBuffer::ValueBuffer(std::shared_ptr<Context> context, polyglue_value_kind kind) : stored_context(std::move(context)), stored_kind(kind) {
    stored_context->live_values.fetch_add(1, std::memory_order_relaxed);
}

ValueBuffer::~ValueBuffer() {
    stored_storage.reset();
    stored_context->retire(stored_context->live_values);
}

std::span<std::uint8_t> ValueBuffer::allocate(std::uint64_t size) {
    if (size == 0) {
        return {};
    }

    stored_storage.reset(std::malloc(static_cast<std::size_t>(size)));

    if (!stored_storage) {
        throw std::bad_alloc{};
    }

    stored_size = size;
    return {static_cast<std::uint8_t*>(stored_storage.get()), static_cast<std::size_t>(size)};
}

polyglue_bytes_view ValueBuffer::view() const noexcept {
    return {static_cast<const std::uint8_t*>(stored_storage.get()), stored_size};
}

}  // namespace polyglue
