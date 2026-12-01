#ifndef POLYGLUE_VALUE_BUFFER_HPP
#define POLYGLUE_VALUE_BUFFER_HPP

#include <polyglue/value.h>

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <span>

#include "context.hpp"

namespace polyglue {

class ValueBuffer {
   public:
    ValueBuffer(std::shared_ptr<Context> context, polyglue_value_kind kind);
    ~ValueBuffer();

    ValueBuffer(const ValueBuffer&) = delete;
    ValueBuffer& operator=(const ValueBuffer&) = delete;

    std::span<std::uint8_t> allocate(std::uint64_t size);
    polyglue_bytes_view view() const noexcept;
    polyglue_value_kind kind() const noexcept { return storedKind; }
    bool counted() const noexcept { return storedCounted; }

   private:
    const std::shared_ptr<Context> storedContext;
    const polyglue_value_kind storedKind;
    std::unique_ptr<void, decltype(&std::free)> storedStorage{nullptr, std::free};
    std::uint64_t storedSize{};
    bool storedCounted = false;
};

}  // namespace polyglue

#endif
