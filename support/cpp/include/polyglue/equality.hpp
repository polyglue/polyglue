#ifndef POLYGLUE_EQUALITY_HPP
#define POLYGLUE_EQUALITY_HPP

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <polyglue/result.hpp>
#include <type_traits>
#include <vector>

namespace polyglue {

// Compares values that hold floating-point numbers by their content: every NaN is equal, and +0 differs from -0.
class Equality {
   public:
    // Compares the members of two objects of one type.
    template <typename T, typename... Members>
    static bool same(const T& left, const T& right, Members T::*... members) noexcept {
        return (value(left.*members, right.*members) && ...);
    }

   private:
    template <typename T>
    static bool value(const T& left, const T& right) noexcept {
        if constexpr (std::is_floating_point_v<T>) {
            return std::isnan(left) || std::isnan(right) ? std::isnan(left) && std::isnan(right) : left == right && std::signbit(left) == std::signbit(right);
        } else {
            return left == right;
        }
    }

    template <typename T>
    static bool value(const std::optional<T>& left, const std::optional<T>& right) noexcept {
        return left.has_value() == right.has_value() && (!left.has_value() || value(*left, *right));
    }

    template <typename T>
    static bool value(const std::vector<T>& left, const std::vector<T>& right) noexcept {
        return std::ranges::equal(left, right, [](const T& first, const T& second) { return value(first, second); });
    }

    template <typename Key, typename T>
    static bool value(const std::map<Key, T>& left, const std::map<Key, T>& right) noexcept {
        return std::ranges::equal(left, right, [](const auto& first, const auto& second) { return first.first == second.first && value(first.second, second.second); });
    }

    template <typename T, typename E>
    static bool value(const Result<T, E>& left, const Result<T, E>& right) noexcept {
        if (left.isSuccess() != right.isSuccess()) {
            return false;
        }

        if (!left.isSuccess()) {
            return value(left.error(), right.error());
        }

        if constexpr (std::is_void_v<T>) {
            return true;
        } else {
            return value(left.value(), right.value());
        }
    }
};

}  // namespace polyglue

#endif
