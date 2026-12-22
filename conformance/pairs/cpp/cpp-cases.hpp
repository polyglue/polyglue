#ifndef CONFORMANCE_PAIRS_CPP_CASES_HPP
#define CONFORMANCE_PAIRS_CPP_CASES_HPP

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace conformance::pairs {

// The case values of C++, written apart from those of every other host.
class CppCases {
   public:
    template <typename T>
    using Table = std::vector<std::pair<std::string, T>>;

    static Table<bool> booleans() {
        return {{"scalars.bool.false", false}, {"scalars.bool.true", true}};
    }

    template <typename T>
    static Table<T> numbers(const std::string& type) {
        using Limits = std::numeric_limits<T>;
        const std::string prefix = "scalars." + type + ".";

        if constexpr (std::is_floating_point_v<T>) {
            return {{prefix + "negative-zero", -T{0}}, {prefix + "nan", Limits::quiet_NaN()}, {prefix + "infinity", Limits::infinity()}, {prefix + "subnormal", Limits::denorm_min()}, {prefix + "maximum", Limits::max()}};
        } else {
            return {{prefix + "minimum", Limits::min()}, {prefix + "maximum", Limits::max()}, {prefix + "zero", T{0}}};
        }
    }

    // The accent of the word is a separate code point, so a host that normalizes text fails.
    static Table<std::string> texts() {
        return {{"strings.string.empty", ""}, {"strings.string.unicode", "Ac\u0327a\u0303o \u6771\u4EAC \U0001F389"}, {"strings.string.embedded-nul", std::string("a\0b", 3)}};
    }

    static Table<std::vector<std::uint8_t>> bytes() {
        std::vector<std::uint8_t> large(std::size_t{1} << 20);

        for (std::size_t index = 0; index < large.size(); ++index) {
            large[index] = static_cast<std::uint8_t>(index * 31 % 251);
        }

        return {{"strings.bytes.empty", {}}, {"strings.bytes.embedded-nul", {0, 1, 0, 255}}, {"strings.bytes.large", std::move(large)}};
    }

    static std::string malformedText() {
        return "a\xFF"
               "b";
    }

    // Two numbers are the same when their bits are equal. Every NaN is the same value.
    template <typename T>
    static bool same(const T& left, const T& right) {
        if constexpr (std::is_floating_point_v<T>) {
            return (std::isnan(left) && std::isnan(right)) || std::memcmp(&left, &right, sizeof(T)) == 0;
        } else {
            return left == right;
        }
    }

    // The value after a known one. The first match counts, because the minimum of an unsigned type is zero.
    template <typename T>
    static T follow(const Table<T>& table, const T& value) {
        for (std::size_t index = 0; index < table.size(); ++index) {
            if (same<T>(table[index].second, value)) {
                return table[(index + 1) % table.size()].second;
            }
        }

        throw std::invalid_argument("C++ received a value that is not a case");
    }
};

}  // namespace conformance::pairs

#endif
