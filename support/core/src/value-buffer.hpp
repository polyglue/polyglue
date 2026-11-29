#ifndef POLYGLUE_VALUE_BUFFER_HPP
#define POLYGLUE_VALUE_BUFFER_HPP

#include <polyglue/value.h>

#include <cstdint>
#include <cstdlib>
#include <memory>

#include "context.hpp"

namespace polyglue {

class ValueBuffer {
   public:
    ValueBuffer(std::shared_ptr<Context> context, pg_value_kind kind);
    ~ValueBuffer();

    ValueBuffer(const ValueBuffer&) = delete;
    ValueBuffer& operator=(const ValueBuffer&) = delete;

    void snapshot(pg_bytes_view input);
    pg_bytes_view view() const noexcept;
    pg_value_kind kind() const noexcept { return kind_; }

   private:
    const std::shared_ptr<Context> context_;
    const pg_value_kind kind_;
    std::unique_ptr<void, decltype(&std::free)> storage_{nullptr, std::free};
    std::uint64_t size_{};
};

}  // namespace polyglue

#endif
