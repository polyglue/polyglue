#ifndef POLYGLUE_UUID_HPP
#define POLYGLUE_UUID_HPP

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace polyglue {

// A uuid holds 16 bytes in network order. Its text form is the canonical 8-4-4-4-12 hexadecimal spelling.
class Uuid {
   public:
    using Bytes = std::array<std::uint8_t, 16>;

    constexpr Uuid() noexcept = default;

    constexpr explicit Uuid(const Bytes& bytes) noexcept : storedBytes(bytes) {}

    // Parsing accepts only the canonical layout, in either letter case, and rejects every other spelling.
    static std::optional<Uuid> parse(std::string_view text) noexcept {
        if (text.size() != 36) {
            return std::nullopt;
        }

        Bytes bytes{};
        std::size_t position = 0;

        for (std::size_t index = 0; index < bytes.size(); ++index) {
            if (position == 8 || position == 13 || position == 18 || position == 23) {
                if (text[position] != '-') {
                    return std::nullopt;
                }

                ++position;
            }

            const auto high = Uuid::digit(text[position]);
            const auto low = Uuid::digit(text[position + 1]);

            if (high < 0 || low < 0) {
                return std::nullopt;
            }

            bytes[index] = static_cast<std::uint8_t>(high * 16 + low);
            position += 2;
        }

        return Uuid(bytes);
    }

    // The text form uses lowercase hexadecimal digits.
    std::string string() const {
        constexpr std::string_view digits = "0123456789abcdef";
        std::string text;
        text.reserve(36);

        for (std::size_t index = 0; index < storedBytes.size(); ++index) {
            if (index == 4 || index == 6 || index == 8 || index == 10) {
                text.push_back('-');
            }

            text.push_back(digits[storedBytes[index] >> 4]);
            text.push_back(digits[storedBytes[index] & 0x0f]);
        }

        return text;
    }

    constexpr const Bytes& bytes() const noexcept {
        return storedBytes;
    }

    constexpr bool operator==(const Uuid& other) const noexcept = default;

    constexpr std::strong_ordering operator<=>(const Uuid& other) const noexcept = default;

   private:
    static constexpr int digit(char character) noexcept {
        if (character >= '0' && character <= '9') {
            return character - '0';
        }

        if (character >= 'a' && character <= 'f') {
            return character - 'a' + 10;
        }

        if (character >= 'A' && character <= 'F') {
            return character - 'A' + 10;
        }

        return -1;
    }

    Bytes storedBytes{};
};

}  // namespace polyglue

#endif
