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
    polyglue_value_kind kind() const noexcept { return stored_kind; }

   private:
    const std::shared_ptr<Context> stored_context;
    const polyglue_value_kind stored_kind;
    std::unique_ptr<void, decltype(&std::free)> stored_storage{nullptr, std::free};
    std::uint64_t stored_size{};
};

}  // namespace polyglue

#endif
