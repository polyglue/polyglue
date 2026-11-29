#include "value-buffer.hpp"

#include <cstddef>
#include <new>
#include <utility>

namespace polyglue {

ValueBuffer::ValueBuffer(std::shared_ptr<Context> context, pg_value_kind kind) : context_(std::move(context)), kind_(kind) {
    context_->live_values.fetch_add(1, std::memory_order_relaxed);
}

ValueBuffer::~ValueBuffer() {
    storage_.reset();
    context_->live_values.fetch_sub(1, std::memory_order_release);
}

std::span<std::uint8_t> ValueBuffer::allocate(std::uint64_t size) {
    if (size == 0) {
        return {};
    }

    storage_.reset(std::malloc(static_cast<std::size_t>(size)));

    if (!storage_) {
        throw std::bad_alloc{};
    }

    size_ = size;
    return {static_cast<std::uint8_t*>(storage_.get()), static_cast<std::size_t>(size)};
}

pg_bytes_view ValueBuffer::view() const noexcept {
    return {static_cast<const std::uint8_t*>(storage_.get()), size_};
}

}  // namespace polyglue
