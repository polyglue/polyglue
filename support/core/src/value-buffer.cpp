#include "value-buffer.hpp"

#include <utility>

namespace polyglue {

ValueBuffer::ValueBuffer(std::shared_ptr<Context> context) : storedContext(std::move(context)) {
    storedCounted = storedContext->reserve(ContextCounter::values);
}

ValueBuffer::~ValueBuffer() {
    storedMemory.reset();
    storedReservation.reset();

    if (storedCounted) {
        storedContext->retire(storedContext->liveValues);
    }
}

bool ValueBuffer::reserve(std::uint64_t size) noexcept {
    return storedReservation.acquire(storedContext->temporaryBytes, size);
}

}  // namespace polyglue
