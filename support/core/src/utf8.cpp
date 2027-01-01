#include "utf8.hpp"

#include <cstddef>

namespace polyglue {

bool Utf8::valid(std::span<const std::uint8_t> input) noexcept {
    for (std::size_t index = 0; index < input.size();) {
        const auto lead = input[index++];

        if (lead < 0x80) {
            continue;
        }

        if (lead < 0xc2 || lead > 0xf4) {
            return false;
        }

        const std::size_t continuation = lead < 0xe0 ? 1 : lead < 0xf0 ? 2
                                                                       : 3;

        if (input.size() - index < continuation) {
            return false;
        }

        const auto lower = lead == 0xe0 ? 0xa0 : lead == 0xf0 ? 0x90
                                                              : 0x80;
        const auto upper = lead == 0xed ? 0x9f : lead == 0xf4 ? 0x8f
                                                              : 0xbf;
        const auto first = input[index++];

        if (first < lower || first > upper) {
            return false;
        }

        for (std::size_t remaining = continuation - 1; remaining != 0; --remaining) {
            const auto next = input[index++];

            if (next < 0x80 || next > 0xbf) {
                return false;
            }
        }
    }

    return true;
}

}  // namespace polyglue
