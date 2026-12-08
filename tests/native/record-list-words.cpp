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
        abi::BytesView label{};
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

    static abi::BytesView view(std::string_view text) {
        return abi::BytesView{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
    }

    static bool equal(abi::BytesView actual, std::string_view expected) {
        return actual.size == expected.size() && (expected.empty() || std::memcmp(actual.data, expected.data(), expected.size()) == 0);
    }

    static Status pack(const std::vector<Item>& items, std::vector<std::uint8_t>& packed) {
        const auto write = [&items](std::uint64_t at, std::uint64_t* words, detail::ByteValues* values) noexcept -> Status {
            words[0] = items[at].number;
            return items[at].labeled ? values->borrow(1, items[at].label) : Status::Ok;
        };
        return detail::RecordListWords::encode(packed, items.size(), width, slots, 1, write);
    }

    static Status unpack(abi::BytesView packed, std::shared_ptr<void>& owner, const Item*& items, std::uint64_t& count) {
        const auto read = [](const std::uint64_t* words, const detail::ByteValues* values, detail::ListViews&, Status invalid, Item& item) noexcept -> Status {
            if (words[1] != 0) {
                return invalid;
            }

            item.number = words[0];
            item.labeled = values->has(1);
            item.label = item.labeled ? values->view(1) : abi::BytesView{};
            return Status::Ok;
        };
        return detail::RecordListWords::decode<Item>(packed, Status::InvalidDescriptor, width, slots, 1, read, owner, items, count);
    }

    static void testElementsRoundTripWithAbsentAndEmptySlots() {
        const std::vector<Item> source{{7, true, view("seven")}, {9, true, view("")}, {11, false, {}}};
        std::vector<std::uint8_t> packed;
        CHECK(pack(source, packed) == Status::Ok);

        std::shared_ptr<void> owner;
        const Item* items = nullptr;
        std::uint64_t count = 0;
        CHECK(unpack({packed.data(), packed.size()}, owner, items, count) == Status::Ok);
        CHECK(count == 3 && owner != nullptr);
        CHECK(items[0].number == 7 && items[0].labeled && equal(items[0].label, "seven"));
        CHECK(items[1].number == 9 && items[1].labeled && items[1].label.size == 0);
        CHECK(items[2].number == 11 && !items[2].labeled);
    }

    static void testAnEmptyListHasNoElements() {
        std::vector<std::uint8_t> packed;
        CHECK(pack({}, packed) == Status::Ok && packed.size() == 8);

        std::shared_ptr<void> owner;
        const Item sentinel{};
        const Item* items = &sentinel;
        std::uint64_t count = 1;
        CHECK(unpack({packed.data(), packed.size()}, owner, items, count) == Status::Ok);
        CHECK(count == 0 && items == nullptr);
    }

    // A list written into a byte value of a word call reads back through the call's list views, which keep the elements alive.
    static void testByteValuesKeepTheDecodedElements() {
        const std::vector<Item> source{{1, true, view("one")}, {2, true, view("two")}};
        const auto values = detail::ByteValues::create(1);
        CHECK(values != nullptr);

        const auto write = [&source](std::uint64_t at, std::uint64_t* words, detail::ByteValues* elementValues) noexcept -> Status {
            words[0] = source[at].number;
            return elementValues->borrow(1, source[at].label);
        };
        CHECK(detail::RecordListWords::write(values.get(), 0, source.size(), width, slots, 1, write) == Status::Ok);
        CHECK(detail::RecordListWords::write(nullptr, 0, source.size(), width, slots, 1, write) == Status::InvalidDescriptor);

        const auto read = [](const std::uint64_t* words, const detail::ByteValues* elementValues, detail::ListViews&, Status, Item& item) noexcept -> Status {
            item.number = words[0];
            item.labeled = true;
            item.label = elementValues->view(1);
            return Status::Ok;
        };
        const Item* items = nullptr;
        std::uint64_t count = 0;

        {
            detail::ListViews lists(values.get());
            CHECK(detail::RecordListWords::read<Item>(values.get(), 0, lists, Status::InvalidArgument, width, slots, 1, read, items, count) == Status::Ok);
            CHECK(count == 2 && items[1].number == 2 && equal(items[1].label, "two"));
        }

        detail::ListViews missing(values.get());
        CHECK(detail::RecordListWords::read<Item>(values.get(), 1, missing, Status::InvalidArgument, width, slots, 1, read, items, count) == Status::InvalidArgument);
        CHECK(detail::RecordListWords::read<Item>(nullptr, 0, missing, Status::InvalidArgument, width, slots, 1, read, items, count) == Status::InvalidArgument);
    }

    static void testMalformedListsAreRejected() {
        const std::vector<Item> source{{5, true, view("five")}};
        std::vector<std::uint8_t> packed;
        CHECK(pack(source, packed) == Status::Ok);

        std::shared_ptr<void> owner;
        const Item* items = nullptr;
        std::uint64_t count = 0;

        for (std::size_t size = 0; size < packed.size(); ++size) {
            CHECK(unpack({packed.data(), size}, owner, items, count) == Status::InvalidDescriptor);
        }

        auto trailing = packed;
        trailing.push_back(0);
        CHECK(unpack({trailing.data(), trailing.size()}, owner, items, count) == Status::InvalidDescriptor);

        auto counted = packed;
        counted[0] = 2;
        CHECK(unpack({counted.data(), counted.size()}, owner, items, count) == Status::InvalidDescriptor);

        auto oversized = packed;
        oversized[8 + 2 * 8] = 200;
        CHECK(unpack({oversized.data(), oversized.size()}, owner, items, count) == Status::InvalidDescriptor);

        auto element = packed;
        element[8 + 8] = 1;
        CHECK(unpack({element.data(), element.size()}, owner, items, count) == Status::InvalidDescriptor);
        CHECK(owner == nullptr);
    }

    // A slot that follows an odd-sized slot starts at an odd offset in the packed value, and its int32 array still reads as an aligned array.
    static void testArraySlotsStayAlignedAfterOddSlots() {
        static constexpr std::uint32_t arraySlots[] = {0, 1};
        const std::vector<std::int32_t> modes{7, -3};
        std::vector<std::uint8_t> packed;
        const auto write = [&modes](std::uint64_t, std::uint64_t*, detail::ByteValues* values) noexcept -> Status {
            const auto named = values->borrow(0, view("apple"));
            return named == Status::Ok ? values->borrowArray<std::int32_t>(1, abi::listI32, {modes.data(), modes.size()}) : named;
        };
        CHECK(detail::RecordListWords::encode(packed, 2, 2, arraySlots, 2, write) == Status::Ok);

        const auto read = [](const std::uint64_t*, const detail::ByteValues* values, detail::ListViews&, Status invalid, abi::ArrayView& item) noexcept -> Status {
            const auto status = values->array<std::int32_t>(1, abi::listI32, item);
            return status == Status::Ok ? status : invalid;
        };
        std::shared_ptr<void> owner;
        const abi::ArrayView* items = nullptr;
        std::uint64_t count = 0;
        CHECK(detail::RecordListWords::decode<abi::ArrayView>({packed.data(), packed.size()}, Status::InvalidDescriptor, 2, arraySlots, 2, read, owner, items, count) == Status::Ok);
        CHECK(count == 2);

        for (std::uint64_t index = 0; index < count; ++index) {
            const auto* values = static_cast<const std::int32_t*>(items[index].data);
            CHECK(items[index].count == 2 && reinterpret_cast<std::uintptr_t>(values) % alignof(std::int32_t) == 0 && values[0] == 7 && values[1] == -3);
        }
    }

    static void testAWriteFailureStopsTheList() {
        std::vector<std::uint8_t> packed;
        const auto write = [](std::uint64_t at, std::uint64_t*, detail::ByteValues*) noexcept -> Status {
            return at == 1 ? Status::InvalidArgument : Status::Ok;
        };
        CHECK(detail::RecordListWords::encode(packed, 3, width, slots, 1, write) == Status::InvalidArgument);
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
