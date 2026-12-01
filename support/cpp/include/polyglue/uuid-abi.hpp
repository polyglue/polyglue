#ifndef POLYGLUE_UUID_ABI_HPP
#define POLYGLUE_UUID_ABI_HPP

#include <polyglue/uuid.h>

#include <cstddef>
#include <cstdint>
#include <polyglue/uuid.hpp>

namespace polyglue::detail {

// The C boundary carries a uuid as its 16 network-order bytes, and the managed bridges carry it as two words, the first holding bytes 0 to 7 and the second bytes 8 to 15, each most significant byte first.
class UuidAbi {
   public:
    static Uuid fromNative(const polyglue_uuid& value) noexcept {
        Uuid::Bytes bytes{};

        for (std::size_t index = 0; index < bytes.size(); ++index) {
            bytes[index] = value.bytes[index];
        }

        return Uuid(bytes);
    }

    static polyglue_uuid toNative(const Uuid& value) noexcept {
        polyglue_uuid native{};

        for (std::size_t index = 0; index < value.bytes().size(); ++index) {
            native.bytes[index] = value.bytes()[index];
        }

        return native;
    }

    static polyglue_uuid fromWords(std::uint64_t high, std::uint64_t low) noexcept {
        polyglue_uuid native{};

        for (std::size_t index = 0; index < 8; ++index) {
            native.bytes[index] = static_cast<std::uint8_t>(high >> (56 - 8 * index));
            native.bytes[index + 8] = static_cast<std::uint8_t>(low >> (56 - 8 * index));
        }

        return native;
    }

    static std::uint64_t high(const polyglue_uuid& value) noexcept {
        return UuidAbi::word(value, 0);
    }

    static std::uint64_t low(const polyglue_uuid& value) noexcept {
        return UuidAbi::word(value, 8);
    }

   private:
    static std::uint64_t word(const polyglue_uuid& value, std::size_t start) noexcept {
        std::uint64_t result = 0;

        for (std::size_t index = 0; index < 8; ++index) {
            result = (result << 8) | value.bytes[start + index];
        }

        return result;
    }
};

}  // namespace polyglue::detail

#endif
