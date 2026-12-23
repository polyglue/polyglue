#ifndef POLYGLUE_VALUE_BUFFER_HPP
#define POLYGLUE_VALUE_BUFFER_HPP

#include <polyglue/value.h>

#include <cstdint>
#include <memory>
#include <span>

#include "context.hpp"
#include "resource-reservation.hpp"

namespace polyglue {

class ValueBuffer {
   public:
    ValueBuffer(std::shared_ptr<Context> context, abi::ValueKind kind);
    ~ValueBuffer();

    ValueBuffer(const ValueBuffer&) = delete;
    ValueBuffer& operator=(const ValueBuffer&) = delete;

    // The bytes are reserved in the budget of the context before they are allocated.
    bool reserve(std::uint64_t size) noexcept;
    std::span<std::uint8_t> allocate(std::uint64_t size);
    abi::BytesView view() const noexcept;
    abi::ValueKind kind() const noexcept { return storedKind; }
    bool counted() const noexcept { return storedCounted; }

   private:
    const std::shared_ptr<Context> storedContext;
    const abi::ValueKind storedKind;
    std::unique_ptr<std::uint8_t[]> storedStorage;
    ResourceReservation storedReservation;
    std::uint64_t storedSize{};
    bool storedCounted = false;
};

}  // namespace polyglue

#endif
