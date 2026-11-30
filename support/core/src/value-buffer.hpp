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
    polyglue_value_kind kind() const noexcept { return kind_; }

   private:
    const std::shared_ptr<Context> context_;
    const polyglue_value_kind kind_;
    std::unique_ptr<void, decltype(&std::free)> storage_{nullptr, std::free};
    std::uint64_t size_{};
};

}  // namespace polyglue

#endif
