#include "value-buffer.hpp"

#include <cstddef>
#include <utility>

namespace polyglue {

ValueBuffer::ValueBuffer(std::shared_ptr<Context> context, abi::ValueKind kind) : storedContext(std::move(context)), storedKind(kind) {
    storedCounted = storedContext->reserve(ContextCounter::values);
}

ValueBuffer::~ValueBuffer() {
    storedStorage.reset();
    storedReservation.reset();

    if (storedCounted) {
        storedContext->retire(storedContext->liveValues);
    }
}

bool ValueBuffer::reserve(std::uint64_t size) noexcept {
    return storedReservation.acquire(storedContext->temporaryBytes, size);
}

std::span<std::uint8_t> ValueBuffer::allocate(std::uint64_t size) {
    if (size == 0) {
        return {};
    }

    // The bytes come from operator new, which aligns them for every scalar array, so one allocation path reports exhaustion.
    storedStorage.reset(new std::uint8_t[static_cast<std::size_t>(size)]);
    storedSize = size;
    return {storedStorage.get(), static_cast<std::size_t>(size)};
}

abi::BytesView ValueBuffer::view() const noexcept {
    return {storedStorage.get(), storedSize};
}

}  // namespace polyglue
