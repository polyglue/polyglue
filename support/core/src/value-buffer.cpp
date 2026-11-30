#include "value-buffer.hpp"

#include <cstddef>
#include <new>
#include <utility>

namespace polyglue {

ValueBuffer::ValueBuffer(std::shared_ptr<Context> context, polyglue_value_kind kind) : storedContext(std::move(context)), storedKind(kind) {
    storedContext->liveValues.fetch_add(1, std::memory_order_relaxed);
}

ValueBuffer::~ValueBuffer() {
    storedStorage.reset();
    storedContext->retire(storedContext->liveValues);
}

std::span<std::uint8_t> ValueBuffer::allocate(std::uint64_t size) {
    if (size == 0) {
        return {};
    }

    storedStorage.reset(std::malloc(static_cast<std::size_t>(size)));

    if (!storedStorage) {
        throw std::bad_alloc{};
    }

    storedSize = size;
    return {static_cast<std::uint8_t*>(storedStorage.get()), static_cast<std::size_t>(size)};
}

polyglue_bytes_view ValueBuffer::view() const noexcept {
    return {static_cast<const std::uint8_t*>(storedStorage.get()), storedSize};
}

}  // namespace polyglue
