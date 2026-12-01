#include <polyglue/abi.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <polyglue/byte-values.hpp>
#include <polyglue/list-views.hpp>
#include <polyglue/record-list-words.hpp>
#include <string_view>
#include <vector>

namespace polyglue::test {

// Checks the packed list layout the Dart, JS and JNI word bridges share: round trips, absent byte slots and every malformed input.
class RecordListWordsTest {
   public:
    struct Item {
        std::uint64_t number = 0;
        bool labeled = false;
        polyglue_bytes_view label{};
    };

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

    static constexpr std::uint32_t width = 2;
    static constexpr std::uint32_t slots[] = {1};

    static polyglue_bytes_view view(std::string_view text) {
        return polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    static bool equal(polyglue_bytes_view actual, std::string_view expected) {
        return actual.size == expected.size() && (expected.empty() || std::memcmp(actual.data, expected.data(), expected.size()) == 0);
    }

    static polyglue_status pack(const std::vector<Item>& items, std::vector<std::uint8_t>& packed) {
        const auto write = [&items](std::uint64_t at, std::uint64_t* words, detail::ByteValues* values) noexcept -> polyglue_status {
            words[0] = items[at].number;
            return items[at].labeled ? values->borrow(1, items[at].label) : POLYGLUE_OK;
        };
        return detail::RecordListWords::encode(packed, items.size(), width, slots, 1, write);
    }

    static polyglue_status unpack(polyglue_bytes_view packed, std::shared_ptr<void>& owner, const Item*& items, std::uint64_t& count) {
        const auto read = [](const std::uint64_t* words, const detail::ByteValues* values, detail::ListViews&, polyglue_status invalid, Item& item) noexcept -> polyglue_status {
            if (words[1] != 0) {
                return invalid;
            }

            item.number = words[0];
            item.labeled = values->has(1);
            item.label = item.labeled ? values->view(1) : polyglue_bytes_view{};
            return POLYGLUE_OK;
        };
        return detail::RecordListWords::decode<Item>(packed, POLYGLUE_INVALID_DESCRIPTOR, width, slots, 1, read, owner, items, count);
    }

    static void testElementsRoundTripWithAbsentAndEmptySlots() {
        const std::vector<Item> source{{7, true, view("seven")}, {9, true, view("")}, {11, false, {}}};
        std::vector<std::uint8_t> packed;
        CHECK(pack(source, packed) == POLYGLUE_OK);

        std::shared_ptr<void> owner;
        const Item* items = nullptr;
        std::uint64_t count = 0;
        CHECK(unpack({packed.data(), packed.size()}, owner, items, count) == POLYGLUE_OK);
        CHECK(count == 3 && owner != nullptr);
        CHECK(items[0].number == 7 && items[0].labeled && equal(items[0].label, "seven"));
        CHECK(items[1].number == 9 && items[1].labeled && items[1].label.size == 0);
        CHECK(items[2].number == 11 && !items[2].labeled);
    }

    static void testAnEmptyListHasNoElements() {
        std::vector<std::uint8_t> packed;
        CHECK(pack({}, packed) == POLYGLUE_OK && packed.size() == 8);

        std::shared_ptr<void> owner;
        const Item sentinel{};
        const Item* items = &sentinel;
        std::uint64_t count = 1;
        CHECK(unpack({packed.data(), packed.size()}, owner, items, count) == POLYGLUE_OK);
        CHECK(count == 0 && items == nullptr);
    }

    // A list written into a byte value of a word call reads back through the call's list views, which keep the elements alive.
    static void testByteValuesKeepTheDecodedElements() {
        const std::vector<Item> source{{1, true, view("one")}, {2, true, view("two")}};
        const auto values = detail::ByteValues::create(1);
        CHECK(values != nullptr);

        const auto write = [&source](std::uint64_t at, std::uint64_t* words, detail::ByteValues* elementValues) noexcept -> polyglue_status {
            words[0] = source[at].number;
            return elementValues->borrow(1, source[at].label);
        };
        CHECK(detail::RecordListWords::write(values.get(), 0, source.size(), width, slots, 1, write) == POLYGLUE_OK);
        CHECK(detail::RecordListWords::write(nullptr, 0, source.size(), width, slots, 1, write) == POLYGLUE_INVALID_DESCRIPTOR);

        const auto read = [](const std::uint64_t* words, const detail::ByteValues* elementValues, detail::ListViews&, polyglue_status, Item& item) noexcept -> polyglue_status {
            item.number = words[0];
            item.labeled = true;
            item.label = elementValues->view(1);
            return POLYGLUE_OK;
        };
        const Item* items = nullptr;
        std::uint64_t count = 0;

        {
            detail::ListViews lists(values.get());
            CHECK(detail::RecordListWords::read<Item>(values.get(), 0, lists, POLYGLUE_INVALID_ARGUMENT, width, slots, 1, read, items, count) == POLYGLUE_OK);
            CHECK(count == 2 && items[1].number == 2 && equal(items[1].label, "two"));
        }

        detail::ListViews missing(values.get());
        CHECK(detail::RecordListWords::read<Item>(values.get(), 1, missing, POLYGLUE_INVALID_ARGUMENT, width, slots, 1, read, items, count) == POLYGLUE_INVALID_ARGUMENT);
        CHECK(detail::RecordListWords::read<Item>(nullptr, 0, missing, POLYGLUE_INVALID_ARGUMENT, width, slots, 1, read, items, count) == POLYGLUE_INVALID_ARGUMENT);
    }

    static void testMalformedListsAreRejected() {
        const std::vector<Item> source{{5, true, view("five")}};
        std::vector<std::uint8_t> packed;
        CHECK(pack(source, packed) == POLYGLUE_OK);

        std::shared_ptr<void> owner;
        const Item* items = nullptr;
        std::uint64_t count = 0;

        for (std::size_t size = 0; size < packed.size(); ++size) {
            CHECK(unpack({packed.data(), size}, owner, items, count) == POLYGLUE_INVALID_DESCRIPTOR);
        }

        auto trailing = packed;
        trailing.push_back(0);
        CHECK(unpack({trailing.data(), trailing.size()}, owner, items, count) == POLYGLUE_INVALID_DESCRIPTOR);

        auto counted = packed;
        counted[0] = 2;
        CHECK(unpack({counted.data(), counted.size()}, owner, items, count) == POLYGLUE_INVALID_DESCRIPTOR);

        auto oversized = packed;
        oversized[8 + 2 * 8] = 200;
        CHECK(unpack({oversized.data(), oversized.size()}, owner, items, count) == POLYGLUE_INVALID_DESCRIPTOR);

        auto element = packed;
        element[8 + 8] = 1;
        CHECK(unpack({element.data(), element.size()}, owner, items, count) == POLYGLUE_INVALID_DESCRIPTOR);
        CHECK(owner == nullptr);
    }

    // A slot that follows an odd-sized slot starts at an odd offset in the packed value, and its int32 array still reads as an aligned array.
    static void testArraySlotsStayAlignedAfterOddSlots() {
        static constexpr std::uint32_t arraySlots[] = {0, 1};
        const std::vector<std::int32_t> modes{7, -3};
        std::vector<std::uint8_t> packed;
        const auto write = [&modes](std::uint64_t, std::uint64_t*, detail::ByteValues* values) noexcept -> polyglue_status {
            const auto named = values->borrow(0, view("apple"));
            return named == POLYGLUE_OK ? values->borrowArray<std::int32_t>(1, POLYGLUE_LIST_I32, {modes.data(), modes.size()}) : named;
        };
        CHECK(detail::RecordListWords::encode(packed, 2, 2, arraySlots, 2, write) == POLYGLUE_OK);

        const auto read = [](const std::uint64_t*, const detail::ByteValues* values, detail::ListViews&, polyglue_status invalid, polyglue_array_view& item) noexcept -> polyglue_status {
            const auto status = values->array<std::int32_t>(1, POLYGLUE_LIST_I32, item);
            return status == POLYGLUE_OK ? status : invalid;
        };
        std::shared_ptr<void> owner;
        const polyglue_array_view* items = nullptr;
        std::uint64_t count = 0;
        CHECK(detail::RecordListWords::decode<polyglue_array_view>({packed.data(), packed.size()}, POLYGLUE_INVALID_DESCRIPTOR, 2, arraySlots, 2, read, owner, items, count) == POLYGLUE_OK);
        CHECK(count == 2);

        for (std::uint64_t index = 0; index < count; ++index) {
            const auto* values = static_cast<const std::int32_t*>(items[index].data);
            CHECK(items[index].count == 2 && reinterpret_cast<std::uintptr_t>(values) % alignof(std::int32_t) == 0 && values[0] == 7 && values[1] == -3);
        }
    }

    static void testAWriteFailureStopsTheList() {
        std::vector<std::uint8_t> packed;
        const auto write = [](std::uint64_t at, std::uint64_t*, detail::ByteValues*) noexcept -> polyglue_status {
            return at == 1 ? POLYGLUE_INVALID_ARGUMENT : POLYGLUE_OK;
        };
        CHECK(detail::RecordListWords::encode(packed, 3, width, slots, 1, write) == POLYGLUE_INVALID_ARGUMENT);
    }

#undef CHECK
};

}  // namespace polyglue::test

int main() {
    polyglue::test::RecordListWordsTest::testElementsRoundTripWithAbsentAndEmptySlots();
    polyglue::test::RecordListWordsTest::testAnEmptyListHasNoElements();
    polyglue::test::RecordListWordsTest::testByteValuesKeepTheDecodedElements();
    polyglue::test::RecordListWordsTest::testMalformedListsAreRejected();
    polyglue::test::RecordListWordsTest::testArraySlotsStayAlignedAfterOddSlots();
    polyglue::test::RecordListWordsTest::testAWriteFailureStopsTheList();
    return 0;
}
