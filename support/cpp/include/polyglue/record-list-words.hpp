#ifndef POLYGLUE_RECORD_LIST_WORDS_HPP
#define POLYGLUE_RECORD_LIST_WORDS_HPP

#include <polyglue/abi.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/list-views.hpp>
#include <vector>

namespace polyglue::detail {

// A list of records, optionals, lists or references crosses a word bridge as one packed byte value. It holds the element count, then each element's words and the bytes of each of its byte slots in slot order. Every number is a little-endian 64-bit word, a byte slot starts with its size and an absent slot is the largest word. The Dart, JS and JNI glue share this layout.
class RecordListWords {
   public:
    static constexpr std::uint64_t absent = std::numeric_limits<std::uint64_t>::max();

    // Reads the packed list in a byte value of a word call. The decoded elements and the bytes they borrow stay alive with the call's list views.
    template <typename Element, typename Read>
    static polyglue_status read(const ByteValues* values, std::uint32_t index, ListViews& lists, polyglue_status invalid, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Read read, const Element*& items, std::uint64_t& count) noexcept {
        if (values == nullptr || !values->has(index)) {
            return invalid;
        }

        std::shared_ptr<void> owner;
        const auto status = decode<Element>(values->view(index), invalid, width, slots, slotCount, read, owner, items, count);

        if (status != POLYGLUE_OK) {
            return status;
        }

        return lists.keep(std::move(owner));
    }

    // Packs a list into a byte value of a word call.
    template <typename Write>
    static polyglue_status write(ByteValues* values, std::uint32_t index, std::uint64_t count, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Write write) noexcept {
        if (values == nullptr) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        try {
            std::vector<std::uint8_t> packed;
            const auto encoded = encode(packed, count, width, slots, slotCount, write);

            if (encoded != POLYGLUE_OK) {
                return encoded;
            }

            polyglue_bytes_view output{};
            const auto allocated = values->allocate(index, packed.size(), output);

            if (allocated == POLYGLUE_OK && !packed.empty()) {
                std::memcpy(const_cast<std::uint8_t*>(output.data), packed.data(), packed.size());
            }

            return allocated;
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }
    }

    // Decodes a packed list into elements that owner keeps alive together with their byte values.
    template <typename Element, typename Read>
    static polyglue_status decode(polyglue_bytes_view packed, polyglue_status invalid, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Read read, std::shared_ptr<void>& owner, const Element*& items, std::uint64_t& count) noexcept {
        try {
            return decodeElements<Element>(packed, invalid, width, slots, slotCount, read, owner, items, count);
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }
    }

    template <typename Write>
    static polyglue_status encode(std::vector<std::uint8_t>& packed, std::uint64_t count, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Write write) {
        std::vector<std::uint64_t> words(width);
        append(packed, count);

        for (std::uint64_t index = 0; index < count; ++index) {
            std::fill(words.begin(), words.end(), 0);
            auto values = slotCount == 0 ? nullptr : ByteValues::create(width);

            if (slotCount != 0 && !values) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }

            const auto encoded = write(index, words.data(), values.get());

            if (encoded != POLYGLUE_OK) {
                return encoded;
            }

            for (const auto word : words) {
                append(packed, word);
            }

            for (std::size_t slot = 0; slot < slotCount; ++slot) {
                if (!values->has(slots[slot])) {
                    append(packed, absent);
                    continue;
                }

                const auto bytes = values->view(slots[slot]);
                append(packed, bytes.size);
                packed.insert(packed.end(), bytes.data, bytes.data + bytes.size);
            }

            if (packed.size() > POLYGLUE_DEFAULT_MAX_VALUE_BYTES) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }
        }

        return POLYGLUE_OK;
    }

   private:
    template <typename Element>
    struct Storage {
        std::vector<Element> items;
        std::vector<std::unique_ptr<ByteValues>> values;
        std::vector<std::unique_ptr<ListViews>> lists;
    };

    class Cursor {
       public:
        explicit Cursor(polyglue_bytes_view bytes) noexcept : storedData(bytes.data), storedRemaining(bytes.size) {}

        bool word(std::uint64_t& value) noexcept {
            if (storedRemaining < 8) {
                return false;
            }

            value = 0;

            for (std::size_t index = 0; index < 8; ++index) {
                value |= static_cast<std::uint64_t>(storedData[index]) << (index * 8);
            }

            advance(8);
            return true;
        }

        bool bytes(std::uint64_t size, polyglue_bytes_view& value) noexcept {
            if (size > storedRemaining) {
                return false;
            }

            value = {storedData, size};
            advance(size);
            return true;
        }

        std::uint64_t remaining() const noexcept {
            return storedRemaining;
        }

       private:
        void advance(std::uint64_t size) noexcept {
            storedData += size;
            storedRemaining -= size;
        }

        const std::uint8_t* storedData;
        std::uint64_t storedRemaining;
    };

    template <typename Element, typename Read>
    static polyglue_status decodeElements(polyglue_bytes_view packed, polyglue_status invalid, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Read read, std::shared_ptr<void>& owner, const Element*& items, std::uint64_t& count) {
        Cursor cursor(packed);
        std::uint64_t total = 0;

        if (width == 0 || !cursor.word(total) || total > cursor.remaining() / (static_cast<std::uint64_t>(width) * 8)) {
            return invalid;
        }

        auto storage = std::make_shared<Storage<Element>>();
        storage->items.resize(static_cast<std::size_t>(total));
        std::vector<std::uint64_t> words(width);

        for (std::uint64_t index = 0; index < total; ++index) {
            for (auto& word : words) {
                if (!cursor.word(word)) {
                    return invalid;
                }
            }

            auto values = slotCount == 0 ? nullptr : ByteValues::create(width);

            if (slotCount != 0 && !values) {
                return POLYGLUE_RESOURCE_EXHAUSTED;
            }

            for (std::size_t slot = 0; slot < slotCount; ++slot) {
                std::uint64_t size = 0;
                polyglue_bytes_view bytes{};

                if (!cursor.word(size)) {
                    return invalid;
                }

                if (size == absent) {
                    continue;
                }

                if (!cursor.bytes(size, bytes)) {
                    return invalid;
                }

                // A slot starts at any byte offset in the packed value, so it gets its own allocation and an array inside it keeps the alignment of its element type.
                polyglue_bytes_view copy{};
                const auto allocated = values->allocate(slots[slot], size, copy);

                if (allocated != POLYGLUE_OK) {
                    return allocated == POLYGLUE_RESOURCE_EXHAUSTED ? allocated : invalid;
                }

                if (size != 0) {
                    std::memcpy(const_cast<std::uint8_t*>(copy.data), bytes.data, static_cast<std::size_t>(size));
                }
            }

            auto lists = std::make_unique<ListViews>(values.get());
            const auto decoded = read(words.data(), static_cast<const ByteValues*>(values.get()), *lists, invalid, storage->items[static_cast<std::size_t>(index)]);

            if (decoded != POLYGLUE_OK) {
                return decoded;
            }

            storage->values.push_back(std::move(values));
            storage->lists.push_back(std::move(lists));
        }

        if (cursor.remaining() != 0) {
            return invalid;
        }

        items = total == 0 ? nullptr : storage->items.data();
        count = total;
        owner = std::move(storage);
        return POLYGLUE_OK;
    }

    static void append(std::vector<std::uint8_t>& packed, std::uint64_t word) {
        for (std::size_t index = 0; index < 8; ++index) {
            packed.push_back(static_cast<std::uint8_t>(word >> (index * 8)));
        }
    }
};

}  // namespace polyglue::detail

#endif
