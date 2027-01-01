#pragma once

#include <cstdint>
#include <type_traits>

namespace polyglue::objc {

// The number of an enum, which becomes the Objective-C enum of the declaration that takes it.
class Nominal {
   public:
    explicit Nominal(std::int32_t value) noexcept : storedValue(value) {}

    operator std::int32_t() const noexcept { return storedValue; }

    template <typename T>
        requires std::is_enum_v<T>
    operator T() const noexcept {
        return static_cast<T>(storedValue);
    }

   private:
    std::int32_t storedValue;
};

}  // namespace polyglue::objc
