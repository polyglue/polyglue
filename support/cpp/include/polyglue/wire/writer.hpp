#ifndef POLYGLUE_WIRE_WRITER_HPP
#define POLYGLUE_WIRE_WRITER_HPP

#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <polyglue/c/memory.hpp>
#include <string>
#include <type_traits>

namespace polyglue::wire {

// Writes the values of a call to a block of bytes that another language reads. The memory keeps the tickets the block names.
class Writer {
   public:
    template <typename Value>
    void write(Value value) {
        static_assert(std::is_trivially_copyable_v<Value>);
        append(&value, sizeof(value));
    }

    void append(const void* data, std::size_t size) {
        storedBytes.append(static_cast<const char*>(data), size);
    }

    void count(std::size_t value, std::size_t size) {
        memory.limits.items(value, size);
        write(static_cast<std::uint32_t>(value));
    }

    void numbers(std::size_t value, std::size_t size) {
        memory.limits.numbers(value, size);
        write(static_cast<std::uint32_t>(value));
    }

    abi::BytesView view() const noexcept { return {reinterpret_cast<const std::uint8_t*>(storedBytes.data()), storedBytes.size()}; }

    c::Memory memory;

   private:
    std::string storedBytes;
};

}  // namespace polyglue::wire

#endif
