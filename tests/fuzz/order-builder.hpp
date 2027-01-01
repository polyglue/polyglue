#ifndef POLYGLUE_FUZZ_ORDER_BUILDER_HPP
#define POLYGLUE_FUZZ_ORDER_BUILDER_HPP

#include <polyglue/time.h>
#include <polyglue/value.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <polyglue/limits.hpp>
#include <set>
#include <string>
#include <vector>

#include "fuzz-input.hpp"
#include "order-values.hpp"

namespace polyglue::fuzz {

// Builds the C value of an order from fuzz input and remembers whether every part of it is valid. Each allocation has the exact size of its items, so a read past them is an error the sanitizer sees.
class OrderBuilder {
   public:
    using Order = OrderValues::Order;
    using OrderView = OrderValues::OrderView;
    using PaymentView = OrderValues::PaymentView;

    explicit OrderBuilder(FuzzInput& input) : storedInput(input) { fill(storedOrder, 1); }

    const OrderView& view() const noexcept { return storedOrder; }
    bool valid() const noexcept { return storedValid; }

   private:
    // The ways a caller gets the pointer and the count of a list wrong. Every other choice is a valid list.
    enum class Fault : std::uint8_t {
        missing = 15,
        tooMany = 14,
        overflowing = 13,
        misaligned = 12,
        cyclic = 11,
    };

    void fill(OrderView& order, std::uint32_t depth) {
        order.paid = storedInput.byte() % 8 == 7 ? 2 : storedInput.byte() % 2;
        order.size = static_cast<std::int32_t>(storedInput.byte() % 8) - 1;
        order.name = bytes(true);
        order.photo = bytes(false);
        order.price = price();
        // clang-format off
        order.tags = list<polyglue_bytes_view>([this](polyglue_bytes_view& item) { item = bytes(true); });
        // clang-format on
        order.codes = codes();
        order.stock = stock();
        order.outcome = outcome();
        order.day = storedInput.byte() % 8 == 7 ? POLYGLUE_DATE_MAX + 1 : static_cast<polyglue_date>(storedInput.byte());
        order.time = storedInput.byte() % 8 == 7 ? -1 : static_cast<polyglue_time>(storedInput.word());
        std::ranges::generate(order.id.bytes, [this] { return storedInput.byte(); });
        fill(order.payment, depth + 1);
        order.parts = orders(depth, &order);
        require(order.paid <= 1 && (order.size == 1 || order.size == 2 || acceptSize(order.size)) && order.day <= POLYGLUE_DATE_MAX && order.time >= 0 && depth <= detail::Limits::maximumDepth);
    }

    void fill(PaymentView& payment, std::uint32_t depth) {
        payment.tag = storedInput.byte() % 6;
        payment.value = nullptr;
        require(depth <= detail::Limits::maximumDepth);

        if (payment.tag == 1) {
            // clang-format off
            payment.value = one<polyglue_bytes_view>([this](polyglue_bytes_view& item) { item = bytes(true); });
            // clang-format on
        } else if (payment.tag == 2) {
            // clang-format off
            payment.value = one<polyglue_list>([this, depth](polyglue_list& item) { item = list<PaymentView>([this, depth](PaymentView& part) { fill(part, depth + 1); }); });
            // clang-format on
        } else if (payment.tag == 3) {
            // clang-format off
            payment.value = one<polyglue_list>([this, depth](polyglue_list& item) { item = orders(depth, nullptr); });
            // clang-format on
        } else {
            require(payment.tag == 0);
        }
    }

    // Most sizes out of range become a valid one, so an input rarely fails on its first enum only.
    bool acceptSize(std::int32_t& size) {
        if (size > 2) {
            size = 1 + size % 2;
            return true;
        }

        return false;
    }

    // A list that holds its own order never ends.
    polyglue_list orders(std::uint32_t depth, const OrderView* owner) {
        // clang-format off
        return list<OrderView>([this, depth](OrderView& item) { fill(item, depth + 1); }, owner);
        // clang-format on
    }

    polyglue_bytes_view bytes(bool text) {
        const auto choice = storedInput.byte() % 16;
        static constexpr std::uint8_t byte = 'a';

        if (choice >= 13) {
            storedValid = false;
            return {choice == 13 ? nullptr : &byte, choice == 13 ? 1 : choice == 14 ? detail::Limits::maximumValue + 1
                                                                                    : UINT64_MAX};
        }

        const std::size_t wanted = storedInput.byte() % 24;
        const auto* start = storedInput.take(wanted);
        const auto size = static_cast<std::size_t>(storedInput.rest() - start);
        auto* copy = allocate<std::uint8_t>(size);
        std::copy_n(start, size, copy);
        const polyglue_bytes_view view{copy, size};
        require(!text || polyglue_value_validate(POLYGLUE_VALUE_UTF8, view, nullptr) == POLYGLUE_OK);
        return view;
    }

    const double* price() {
        const auto choice = storedInput.byte() % 8;

        if (choice == 7) {
            storedValid = false;
            return misaligned<double>();
        }

        if (choice % 2 == 0) {
            return nullptr;
        }

        auto* value = allocate<double>(1);
        *value = static_cast<double>(storedInput.word()) / 100;
        return value;
    }

    polyglue_list codes() {
        std::set<std::int32_t> known;
        // clang-format off
        return list<std::int32_t>([this, &known](std::int32_t& item) {
            item = storedInput.byte();
            require(known.insert(item).second);
        });
        // clang-format on
    }

    polyglue_map stock() {
        std::set<std::string> known;
        // clang-format off
        const auto keys = list<polyglue_bytes_view>([this, &known](polyglue_bytes_view& item) {
            item = bytes(true);

            if (item.data != nullptr && item.size < 24) {
                require(known.emplace(reinterpret_cast<const char*>(item.data), static_cast<std::size_t>(item.size)).second);
            }
        });
        // clang-format on

        if (keys.count > 4 || keys.count == 0) {
            return {keys.items, nullptr, keys.count};
        }

        if (storedInput.byte() % 8 == 7) {
            storedValid = false;
            return {keys.items, nullptr, keys.count};
        }

        auto* values = allocate<std::int64_t>(static_cast<std::size_t>(keys.count));
        // clang-format off
        std::generate_n(values, keys.count, [this] { return static_cast<std::int64_t>(storedInput.wide()); });
        // clang-format on
        return {keys.items, values, keys.count};
    }

    polyglue_result outcome() {
        const auto choice = storedInput.byte() % 8;

        if (choice >= 6) {
            storedValid = false;
            return {choice == 6 ? 2u : 1u, nullptr};
        }

        if (choice % 2 == 0) {
            // clang-format off
            return {0, one<polyglue_bytes_view>([this](polyglue_bytes_view& item) { item = bytes(true); })};
            // clang-format on
        }

        // clang-format off
        return {1, one<std::int32_t>([](std::int32_t& item) { item = 2; })};
        // clang-format on
    }

    template <typename Item, typename Fill>
    const Item* one(Fill fillItem) {
        if (storedInput.byte() % 16 == 15) {
            storedValid = false;
            return nullptr;
        }

        auto* item = allocate<Item>(1);
        fillItem(*item);
        return item;
    }

    template <typename Item, typename Fill>
    polyglue_list list(Fill fillItem, const Item* owner = nullptr) {
        const auto choice = static_cast<Fault>(storedInput.byte() % 16);
        const auto broken = choice >= Fault::misaligned || (choice == Fault::cyclic && owner != nullptr);

        if (broken) {
            storedValid = false;
        }

        if (choice == Fault::cyclic && owner != nullptr) {
            return {owner, 1};
        }

        if (choice == Fault::missing) {
            return {nullptr, 1u + storedInput.byte()};
        }

        if (broken) {
            return {misaligned<Item>(), choice == Fault::misaligned ? 1 : choice == Fault::tooMany ? detail::Limits::maximumItems + 1
                                                                                                   : UINT64_MAX};
        }

        const std::size_t count = storedInput.byte() % 4;
        auto* items = allocate<Item>(count);
        std::for_each_n(items, count, fillItem);
        return {items, count};
    }

    template <typename Item>
    const Item* misaligned() {
        return reinterpret_cast<const Item*>(allocate<std::uint8_t>(sizeof(Item) + 1) + 1);
    }

    template <typename Item>
    Item* allocate(std::size_t count) {
        storedBlocks.push_back(std::make_unique<std::byte[]>(count * sizeof(Item)));
        return reinterpret_cast<Item*>(storedBlocks.back().get());
    }

    void require(bool condition) noexcept { storedValid = storedValid && condition; }

    FuzzInput& storedInput;
    OrderView storedOrder{};
    std::vector<std::unique_ptr<std::byte[]>> storedBlocks;
    bool storedValid = true;
};

}  // namespace polyglue::fuzz

#endif
