#ifndef POLYGLUE_BOOL_ARRAY_HPP
#define POLYGLUE_BOOL_ARRAY_HPP

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace polyglue {

class BoolArray {
   public:
    BoolArray() = default;

    BoolArray(std::initializer_list<bool> values) {
        stored_bytes.reserve(values.size());

        for (const bool value : values) {
            push_back(value);
        }
    }

    void push_back(bool value) { stored_bytes.push_back(value ? 1 : 0); }
    bool operator[](std::size_t index) const noexcept { return stored_bytes[index] != 0; }
    std::size_t size() const noexcept { return stored_bytes.size(); }
    bool empty() const noexcept { return stored_bytes.empty(); }
    friend bool operator==(const BoolArray&, const BoolArray&) = default;

   private:
    friend class ScalarArray;
    std::vector<std::uint8_t> stored_bytes;
};

}  // namespace polyglue

#endif
