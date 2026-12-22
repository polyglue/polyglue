#ifndef POLYGLUE_FUZZ_LIST_ELEMENTS_HPP
#define POLYGLUE_FUZZ_LIST_ELEMENTS_HPP

#include <polyglue/list.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "fuzz-input.hpp"

namespace polyglue::fuzz {

// Splits the rest of an input into list elements, each prefixed by a one-byte length, and compares a list read back with them.
class ListElements {
   public:
    explicit ListElements(FuzzInput& input) {
        while (input.remaining() != 0 && storedElements.size() < 64) {
            const std::size_t length = input.byte() % 33;
            const auto* start = input.take(length);
            const auto taken = static_cast<std::size_t>(input.rest() - start);
            storedElements.push_back({taken == 0 ? nullptr : start, taken});
        }
    }

    polyglue_list_view view() const noexcept {
        return {storedElements.data(), storedElements.size()};
    }

    bool matches(const polyglue_list_access* access) const noexcept {
        if (polyglue_list_count(access) != storedElements.size()) {
            return false;
        }

        for (std::size_t index = 0; index < storedElements.size(); ++index) {
            polyglue_bytes_view item{};

            if (polyglue_list_get(access, index, &item, nullptr) != POLYGLUE_OK || item.size != storedElements[index].size) {
                return false;
            }

            if (item.size != 0 && std::memcmp(item.data, storedElements[index].data, item.size) != 0) {
                return false;
            }
        }

        polyglue_bytes_view outside{};
        return polyglue_list_get(access, storedElements.size(), &outside, nullptr) != POLYGLUE_OK;
    }

   private:
    std::vector<polyglue_bytes_view> storedElements;
};

}  // namespace polyglue::fuzz

#endif
