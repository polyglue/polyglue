#include <polyglue/list-capture.h>
#include <polyglue/list.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "fuzz-input.hpp"
#include "list-elements.hpp"

namespace polyglue::fuzz {

// Unpacks arbitrary bytes as a packed list, which must fail cleanly or yield readable elements, and round-trips a list packed from structured input.
class PackedLists {
   public:
    static void check(const std::uint8_t* data, std::size_t size) {
        FuzzInput input(data, size);
        const polyglue_list_kind kind = 14 + input.byte() % 2;
        const auto raw = polyglue_list_unpack(kind, {input.rest(), input.remaining()}, readAll, nullptr, nullptr);
        FuzzInput::require(raw <= POLYGLUE_STATUS_LAST, "arbitrary packed bytes give a typed status");

        const ListElements elements(input);
        std::vector<std::uint8_t> packed;
        const auto measured = polyglue_list_pack(kind, elements.view(), allocate, &packed, nullptr);

        if (measured != POLYGLUE_OK) {
            FuzzInput::require(polyglue_list_validate(kind, elements.view(), nullptr) != POLYGLUE_OK, "packing fails only for an invalid list");
            return;
        }

        Expected expected{&elements, false};
        FuzzInput::require(polyglue_list_unpack(kind, {packed.data(), packed.size()}, compare, &expected, nullptr) == POLYGLUE_OK && expected.matched, "a packed list unpacks unchanged");
    }

   private:
    struct Expected {
        const ListElements* elements;
        bool matched;
    };

    static polyglue_status POLYGLUE_CALL allocate(void* cookie, std::uint64_t size, std::uint8_t** output) {
        auto& packed = *static_cast<std::vector<std::uint8_t>*>(cookie);
        packed.assign(static_cast<std::size_t>(size), 0);
        *output = packed.data();
        return POLYGLUE_OK;
    }

    static polyglue_status POLYGLUE_CALL readAll(void*, const polyglue_list_access* access) {
        const auto count = polyglue_list_count(access);

        for (std::uint64_t index = 0; index < count; ++index) {
            polyglue_bytes_view item{};
            FuzzInput::require(polyglue_list_get(access, index, &item, nullptr) == POLYGLUE_OK, "every counted element is readable");
            volatile std::uint8_t touched = 0;

            for (std::uint64_t offset = 0; offset < item.size; ++offset) {
                touched = touched ^ item.data[offset];
            }
        }

        return POLYGLUE_OK;
    }

    static polyglue_status POLYGLUE_CALL compare(void* cookie, const polyglue_list_access* access) {
        auto& expected = *static_cast<Expected*>(cookie);
        expected.matched = expected.elements->matches(access);
        return POLYGLUE_OK;
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::PackedLists::check(data, size);
    return 0;
}
