#ifndef POLYGLUE_WIRE_READER_HPP
#define POLYGLUE_WIRE_READER_HPP

#include <polyglue/value.h>

#include <cstdint>
#include <cstring>
#include <polyglue/limits.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <type_traits>

namespace polyglue::wire {

// Reads the values of a call from a block of bytes that another language wrote.
class Reader {
   public:
    explicit Reader(abi::BytesView view) : storedData(view.data), storedLeft(view.size) { require(view.size == 0 || view.data != nullptr); }

    // A number, or a struct of numbers, in the byte order of the machine and without padding before it.
    template <typename Value>
    Value read() {
        static_assert(std::is_trivially_copyable_v<Value>);
        Value value;
        std::memcpy(&value, take(sizeof(Value)), sizeof(Value));
        return value;
    }

    // The next bytes of the block.
    const std::uint8_t* take(std::uint64_t size) {
        require(size <= storedLeft);
        const auto* data = storedData;
        storedData += size;
        storedLeft -= size;
        return data;
    }

    // The number of items that follow. Each item takes at least one byte, so a wrong count fails before memory is reserved for it.
    std::uint32_t count(std::size_t size) {
        const auto value = read<std::uint32_t>();
        require(value <= storedLeft);
        limits.items(value, size);
        return value;
    }

    // The number of numbers of a list, which is one block.
    std::uint32_t numbers(std::size_t size) {
        const auto value = read<std::uint32_t>();
        require(value <= storedLeft);
        limits.numbers(value, size);
        return value;
    }

    // A flag of an optional value or a result.
    bool flag() {
        const auto value = read<std::uint8_t>();
        require(value <= 1);
        return value != 0;
    }

    void finish() const { require(storedLeft == 0); }

    static void require(bool condition) {
        if (!condition) {
            throw RuntimeError(Status::InvalidArgument);
        }
    }

    detail::Limits limits;

   private:
    const std::uint8_t* storedData;
    std::uint64_t storedLeft;
};

}  // namespace polyglue::wire

#endif
