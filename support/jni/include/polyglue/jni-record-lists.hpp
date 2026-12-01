#ifndef POLYGLUE_JNI_RECORD_LISTS_HPP
#define POLYGLUE_JNI_RECORD_LISTS_HPP

#include <jni.h>
#include <polyglue/abi.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <polyglue/byte-values.hpp>
#include <polyglue/jni-byte-arrays.hpp>
#include <polyglue/list-views.hpp>
#include <vector>

namespace polyglue::jni {

// A list of records, references or other owned elements crosses the JVM as one byte array. It holds the element count, then each element's words and the bytes of each of its byte slots, every number as a little-endian 64-bit word and an absent slot as the largest word.
class RecordLists {
   public:
    static constexpr std::uint64_t absent = std::numeric_limits<std::uint64_t>::max();

    template <typename Element, typename Read>
    static polyglue_status read(ByteArrays& references, jsize index, ByteArrays::Snapshot& snapshot, polyglue_status invalid, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Read read, const Element*& items, std::uint64_t& count) noexcept {
        const auto status = references.read(index, snapshot, invalid);

        if (status != POLYGLUE_OK) {
            return status;
        }

        try {
            return decode(snapshot, invalid, width, slots, slotCount, read, items, count);
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }
    }

    template <typename Write>
    static polyglue_status write(ByteArrays& references, jsize index, std::uint64_t count, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Write write) noexcept {
        try {
            std::vector<std::uint8_t> packed;
            const auto encoded = encode(packed, count, width, slots, slotCount, write);

            if (encoded != POLYGLUE_OK) {
                return encoded;
            }

            return references.write(index, {packed.data(), packed.size()});
        } catch (const std::bad_alloc&) {
            return POLYGLUE_RESOURCE_EXHAUSTED;
        }
    }

   private:
    template <typename Element>
    struct Storage {
        std::vector<Element> items;
        std::vector<std::unique_ptr<polyglue::detail::ByteValues>> values;
        std::vector<std::unique_ptr<polyglue::detail::ListViews>> lists;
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

        std::uint64_t remaining() const noexcept { return storedRemaining; }

       private:
        void advance(std::uint64_t size) noexcept {
            storedData += size;
            storedRemaining -= size;
        }

        const std::uint8_t* storedData;
        std::uint64_t storedRemaining;
    };

    template <typename Element, typename Read>
    static polyglue_status decode(ByteArrays::Snapshot& snapshot, polyglue_status invalid, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Read read, const Element*& items, std::uint64_t& count) {
        Cursor cursor(snapshot.view());
        std::uint64_t total = 0;

        if (!cursor.word(total) || total > cursor.remaining() / (static_cast<std::uint64_t>(width) * 8)) {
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

            auto values = slotCount == 0 ? nullptr : polyglue::detail::ByteValues::create(width);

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

                if (!cursor.bytes(size, bytes) || values->borrow(slots[slot], bytes) != POLYGLUE_OK) {
                    return invalid;
                }
            }

            auto lists = std::make_unique<polyglue::detail::ListViews>(values.get());
            const auto decoded = read(words.data(), static_cast<const polyglue::detail::ByteValues*>(values.get()), *lists, invalid, storage->items[static_cast<std::size_t>(index)]);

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
        snapshot.keep(std::move(storage));
        return POLYGLUE_OK;
    }

    template <typename Write>
    static polyglue_status encode(std::vector<std::uint8_t>& packed, std::uint64_t count, std::uint32_t width, const std::uint32_t* slots, std::size_t slotCount, Write write) {
        std::vector<std::uint64_t> words(width);
        append(packed, count);

        for (std::uint64_t index = 0; index < count; ++index) {
            std::fill(words.begin(), words.end(), 0);
            auto values = slotCount == 0 ? nullptr : polyglue::detail::ByteValues::create(width);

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

    static void append(std::vector<std::uint8_t>& packed, std::uint64_t word) {
        for (std::size_t index = 0; index < 8; ++index) {
            packed.push_back(static_cast<std::uint8_t>(word >> (index * 8)));
        }
    }
};

}  // namespace polyglue::jni

#endif
