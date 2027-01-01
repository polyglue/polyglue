#ifndef CONFORMANCE_PAIRS_CPP_BYTES_HPP
#define CONFORMANCE_PAIRS_CPP_BYTES_HPP

#include <cstdint>
#include <polyglue/data-ref.hpp>
#include <span>
#include <vector>

namespace conformance::pairs {

// Bytes that count up from the first one, and their sum.
class CppBytes {
   public:
    static std::vector<std::uint8_t> range(std::int32_t first, std::int32_t size) {
        std::vector<std::uint8_t> bytes;

        for (std::int32_t index = 0; index < size; ++index) {
            bytes.push_back(static_cast<std::uint8_t>(first + index));
        }

        return bytes;
    }

    static polyglue::DataRef create(std::int32_t first, std::int32_t size) {
        auto data = polyglue::DataRef::allocate(static_cast<std::uint64_t>(size));
        fill(data, first);
        return data;
    }

    static void fill(polyglue::DataRef& data, std::int32_t first) {
        // clang-format off
        data.write([first](std::span<std::uint8_t> view) {
            for (std::size_t index = 0; index < view.size(); ++index) {
                view[index] = static_cast<std::uint8_t>(first + static_cast<std::int32_t>(index));
            }
        });
        // clang-format on
    }

    static std::uint32_t sum(std::span<const std::uint8_t> view) {
        std::uint32_t total = 0;

        for (const auto byte : view) {
            total += byte;
        }

        return total;
    }

    static std::uint32_t sum(const polyglue::DataRef& data) {
        std::uint32_t total = 0;
        data.read([&total](std::span<const std::uint8_t> view) { total = sum(view); });
        return total;
    }
};

}  // namespace conformance::pairs

#endif
