#ifndef POLYGLUE_VALUE_BUFFER_HPP
#define POLYGLUE_VALUE_BUFFER_HPP

#include <cstdint>
#include <memory>

#include "async-payload.hpp"
#include "context.hpp"
#include "resource-reservation.hpp"

namespace polyglue {

// The memory a value of C or of the wire borrows from, until its owner is released.
class ValueBuffer {
   public:
    explicit ValueBuffer(std::shared_ptr<Context> context);
    ~ValueBuffer();

    ValueBuffer(const ValueBuffer&) = delete;
    ValueBuffer& operator=(const ValueBuffer&) = delete;

    // The bytes count in the budget of the context.
    bool reserve(std::uint64_t size) noexcept;
    void adopt(abi::Payload& memory) noexcept { storedMemory.accept(memory); }
    bool counted() const noexcept { return storedCounted; }

   private:
    const std::shared_ptr<Context> storedContext;
    AsyncPayload storedMemory;
    ResourceReservation storedReservation;
    bool storedCounted = false;
};

}  // namespace polyglue

#endif
