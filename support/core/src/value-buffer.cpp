#include "value-buffer.hpp"

#include <cstddef>
#include <cstring>
#include <utility>

namespace polyglue {

ValueBuffer::ValueBuffer(std::shared_ptr<Context> context, pg_value_kind kind) : context_(std::move(context)), kind_(kind) {
    context_->live_values.fetch_add(1, std::memory_order_relaxed);
}

ValueBuffer::~ValueBuffer() {
    std::vector<std::uint8_t>().swap(bytes_);
    context_->live_values.fetch_sub(1, std::memory_order_release);
}

void ValueBuffer::snapshot(pg_bytes_view input) {
    if (input.size == 0) {
        return;
    }

    bytes_.resize(static_cast<std::size_t>(input.size));
    std::memcpy(bytes_.data(), input.data, bytes_.size());
}

pg_bytes_view ValueBuffer::view() const noexcept {
    return {bytes_.data(), static_cast<std::uint64_t>(bytes_.size())};
}

}  // namespace polyglue
