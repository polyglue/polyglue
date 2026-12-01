#include <polyglue/abi.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <polyglue/byte-values.hpp>
#include <polyglue/list-views.hpp>
#include <polyglue/record-list-words.hpp>
#include <vector>

#include "fuzz-input.hpp"

namespace polyglue::fuzz {

// Decodes arbitrary bytes as a packed record list with a fuzzed layout, then re-encodes what it accepted and decodes that again, which must give the same elements.
class RecordListWords {
   public:
    struct Element {
        std::uint64_t words[4]{};
        bool present[4]{};
        polyglue_bytes_view bytes[4]{};
    };

    static void check(const std::uint8_t* data, std::size_t size) {
        FuzzInput input(data, size);
        const std::uint32_t width = 1 + input.byte() % 4;
        const auto mask = input.byte();
        std::vector<std::uint32_t> slots;

        for (std::uint32_t slot = 0; slot < width; ++slot) {
            if ((mask >> slot) & 1) {
                slots.push_back(slot);
            }
        }

        const Layout layout{width, slots};
        std::shared_ptr<void> owner;
        const Element* items = nullptr;
        std::uint64_t count = 0;
        const auto decoded = decode(layout, {input.rest(), input.remaining()}, owner, items, count);
        FuzzInput::require(decoded == POLYGLUE_OK || decoded == POLYGLUE_INVALID_DESCRIPTOR || decoded == POLYGLUE_RESOURCE_EXHAUSTED, "arbitrary bytes decode or fail with a typed status");

        if (decoded != POLYGLUE_OK) {
            return;
        }

        std::vector<std::uint8_t> packed;
        const auto write = [&layout, items](std::uint64_t at, std::uint64_t* words, detail::ByteValues* values) noexcept -> polyglue_status {
            for (std::uint32_t word = 0; word < layout.width; ++word) {
                words[word] = items[at].words[word];
            }

            for (const auto slot : layout.slots) {
                if (items[at].present[slot]) {
                    const auto status = values->borrow(slot, items[at].bytes[slot]);

                    if (status != POLYGLUE_OK) {
                        return status;
                    }
                }
            }

            return POLYGLUE_OK;
        };
        FuzzInput::require(detail::RecordListWords::encode(packed, count, layout.width, layout.slots.data(), layout.slots.size(), write) == POLYGLUE_OK, "an accepted list encodes again");

        std::shared_ptr<void> secondOwner;
        const Element* second = nullptr;
        std::uint64_t secondCount = 0;
        FuzzInput::require(decode(layout, {packed.data(), packed.size()}, secondOwner, second, secondCount) == POLYGLUE_OK && secondCount == count, "the re-encoded list decodes");

        for (std::uint64_t index = 0; index < count; ++index) {
            FuzzInput::require(same(layout, items[index], second[index]), "every element survives a round trip");
        }
    }

   private:
    struct Layout {
        std::uint32_t width;
        std::vector<std::uint32_t> slots;
    };

    static polyglue_status decode(const Layout& layout, polyglue_bytes_view packed, std::shared_ptr<void>& owner, const Element*& items, std::uint64_t& count) {
        const auto read = [&layout](const std::uint64_t* words, const detail::ByteValues* values, detail::ListViews&, polyglue_status, Element& element) noexcept -> polyglue_status {
            for (std::uint32_t word = 0; word < layout.width; ++word) {
                element.words[word] = words[word];
            }

            for (const auto slot : layout.slots) {
                element.present[slot] = values->has(slot);
                element.bytes[slot] = element.present[slot] ? values->view(slot) : polyglue_bytes_view{};
            }

            return POLYGLUE_OK;
        };
        return detail::RecordListWords::decode<Element>(packed, POLYGLUE_INVALID_DESCRIPTOR, layout.width, layout.slots.data(), layout.slots.size(), read, owner, items, count);
    }

    static bool same(const Layout& layout, const Element& first, const Element& second) {
        for (std::uint32_t word = 0; word < layout.width; ++word) {
            if (first.words[word] != second.words[word]) {
                return false;
            }
        }

        for (const auto slot : layout.slots) {
            if (first.present[slot] != second.present[slot] || first.bytes[slot].size != second.bytes[slot].size) {
                return false;
            }

            if (first.bytes[slot].size != 0 && std::memcmp(first.bytes[slot].data, second.bytes[slot].data, first.bytes[slot].size) != 0) {
                return false;
            }
        }

        return true;
    }
};

}  // namespace polyglue::fuzz

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    polyglue::fuzz::RecordListWords::check(data, size);
    return 0;
}
