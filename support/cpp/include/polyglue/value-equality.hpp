#ifndef POLYGLUE_VALUE_EQUALITY_HPP
#define POLYGLUE_VALUE_EQUALITY_HPP

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <polyglue/result.hpp>
#include <type_traits>
#include <vector>

namespace polyglue {

// The structural equality of generated records (section 5.8). All NaNs are equal and +0 differs from -0, which is an equality policy, not a change to arithmetic. Containers, optionals and results compare their contents with the same rule.
class ValueEquality {
   public:
    template <typename T>
    static bool same(const T& left, const T& right) noexcept {
        if constexpr (std::is_floating_point_v<T>) {
            if (std::isnan(left) || std::isnan(right)) {
                return std::isnan(left) && std::isnan(right);
            }

            return left == right && std::signbit(left) == std::signbit(right);
        } else {
            return left == right;
        }
    }

    template <typename T>
    static bool same(const std::optional<T>& left, const std::optional<T>& right) noexcept {
        return left.has_value() == right.has_value() && (!left.has_value() || same(*left, *right));
    }

    template <typename T, typename Allocator>
    static bool same(const std::vector<T, Allocator>& left, const std::vector<T, Allocator>& right) noexcept {
        return std::ranges::equal(left, right, [](const T& first, const T& second) { return same(first, second); });
    }

    // Map keys are bool, integers, strings, enums or uuids, which compare exactly, so only the values need the float rule.
    template <typename Key, typename Value, typename Compare, typename Allocator>
    static bool same(const std::map<Key, Value, Compare, Allocator>& left, const std::map<Key, Value, Compare, Allocator>& right) noexcept {
        return std::ranges::equal(left, right, [](const auto& first, const auto& second) { return first.first == second.first && same(first.second, second.second); });
    }

    template <typename T, typename E>
    static bool same(const Result<T, E>& left, const Result<T, E>& right) noexcept {
        if (left.isSuccess() != right.isSuccess()) {
            return false;
        }

        if (!left.isSuccess()) {
            return same(left.error(), right.error());
        }

        if constexpr (std::is_void_v<T>) {
            return true;
        } else {
            return same(left.value(), right.value());
        }
    }
};

}  // namespace polyglue

#endif
