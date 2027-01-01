#ifndef POLYGLUE_VALUE_SIZE_HPP
#define POLYGLUE_VALUE_SIZE_HPP

#include <cstddef>
#include <cstdint>

namespace polyglue::detail {

// The bytes a value counts while it waits in a queue: its object and the elements it owns directly.
class ValueSize {
   public:
    template <typename T>
    static std::uint64_t of(const T& value) noexcept {
        if constexpr (requires { value.size() * sizeof(typename T::value_type); }) {
            return sizeof(T) + value.size() * sizeof(typename T::value_type);
        } else {
            return sizeof(T);
        }
    }
};

}  // namespace polyglue::detail

#endif
