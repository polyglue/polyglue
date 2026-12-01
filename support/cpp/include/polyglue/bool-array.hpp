#ifndef POLYGLUE_BOOL_ARRAY_HPP
#define POLYGLUE_BOOL_ARRAY_HPP

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace polyglue {

namespace detail {

class ScalarArray;

}  // namespace detail

class BoolArray {
   public:
    BoolArray() = default;

    BoolArray(std::initializer_list<bool> values) {
        storedBytes.reserve(values.size());

        for (const bool value : values) {
            push_back(value);
        }
    }

    void push_back(bool value) { storedBytes.push_back(value ? 1 : 0); }
    bool operator[](std::size_t index) const noexcept { return storedBytes[index] != 0; }
    std::size_t size() const noexcept { return storedBytes.size(); }
    bool empty() const noexcept { return storedBytes.empty(); }
    friend bool operator==(const BoolArray&, const BoolArray&) = default;

   private:
    friend class detail::ScalarArray;
    std::vector<std::uint8_t> storedBytes;
};

}  // namespace polyglue

#endif
