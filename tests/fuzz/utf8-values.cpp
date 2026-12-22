#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "fuzz-input.hpp"
#include "runtime-scope.hpp"

namespace polyglue::fuzz {

// Compares the runtime's UTF-8 check with an independent strict decoder, then round-trips every accepted text through an owned value.
class Utf8Values {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        const polyglue_bytes_view view{data, size};
        const auto accepted = polyglue_value_validate(POLYGLUE_VALUE_UTF8, view, nullptr) == POLYGLUE_OK;
        FuzzInput::require(accepted == valid(data, size), "the UTF-8 check matches the strict decoder");

        polyglue_token owner{};
        const auto copied = polyglue_value_copy(RuntimeScope::context(), POLYGLUE_VALUE_UTF8, view, &owner, nullptr);
        FuzzInput::require((copied == POLYGLUE_OK) == accepted, "only valid text becomes a value");

        if (copied != POLYGLUE_OK) {
            FuzzInput::require(owner.ticket == 0, "a rejected copy publishes nothing");
            return;
        }

        Expected expected{data, size, false};
        FuzzInput::require(polyglue_value_read(owner, POLYGLUE_VALUE_UTF8, compare, &expected, nullptr) == POLYGLUE_OK && expected.matched, "the value reads back unchanged");
        FuzzInput::require(polyglue_value_release(owner, nullptr) == POLYGLUE_OK, "the value releases once");
    }

   private:
    struct Expected {
        const std::uint8_t* data;
        std::size_t size;
        bool matched;
    };

    static polyglue_status POLYGLUE_CALL compare(void* cookie, polyglue_bytes_view view) {
        auto& expected = *static_cast<Expected*>(cookie);
        expected.matched = view.size == expected.size && (view.size == 0 || std::memcmp(view.data, expected.data, view.size) == 0);
        return POLYGLUE_OK;
    }

    // Accepts shortest forms only, no surrogates and nothing above U+10FFFF, as RFC 3629 defines UTF-8.
    static bool valid(const std::uint8_t* data, std::size_t size) {
        std::size_t index = 0;

        while (index < size) {
            const auto lead = data[index];

            if (lead < 0x80) {
                ++index;
                continue;
            }

            std::size_t length = 0;
            std::uint32_t scalar = 0;

            if (lead >= 0xc2 && lead <= 0xdf) {
                length = 2;
                scalar = lead & 0x1f;
            } else if (lead >= 0xe0 && lead <= 0xef) {
                length = 3;
                scalar = lead & 0x0f;
            } else if (lead >= 0xf0 && lead <= 0xf4) {
                length = 4;
                scalar = lead & 0x07;
            } else {
                return false;
            }

            if (size - index < length) {
                return false;
            }

            for (std::size_t offset = 1; offset < length; ++offset) {
                const auto next = data[index + offset];

                if ((next & 0xc0) != 0x80) {
                    return false;
                }

                scalar = (scalar << 6) | (next & 0x3f);
            }

            const std::uint32_t minimum = length == 2 ? 0x80 : length == 3 ? 0x800
                                                                           : 0x10000;

            if (scalar < minimum || scalar > 0x10ffff || (scalar >= 0xd800 && scalar <= 0xdfff)) {
                return false;
            }

            index += length;
        }

        return true;
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::Utf8Values::check(data, size);
    return 0;
}
