#ifndef POLYGLUE_FUZZ_ORDER_VALUES_HPP
#define POLYGLUE_FUZZ_ORDER_VALUES_HPP

#include <polyglue/time.h>
#include <polyglue/uuid.h>
#include <polyglue/value.h>

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <polyglue/bridge/enum.hpp>
#include <polyglue/bridge/record.hpp>
#include <polyglue/c/convert.hpp>
#include <polyglue/equality.hpp>
#include <polyglue/result.hpp>
#include <polyglue/uuid.hpp>
#include <set>
#include <string>
#include <variant>
#include <vector>

namespace polyglue::fuzz {

// A record and a variant that list each other, in C++ and in C, written as the generator writes them.
class OrderValues {
   public:
    enum class Size : std::int32_t {
        Small = 1,
        Large = 2,
    };

    struct Order;

    struct Payment {
        struct None {
            bool operator==(const None&) const = default;
        };

        struct Card {
            std::string value;

            bool operator==(const Card& other) const { return Equality::same(*this, other, &Card::value); }
        };

        struct Split {
            std::vector<Payment> value;

            bool operator==(const Split& other) const { return Equality::same(*this, other, &Split::value); }
        };

        struct Refund {
            std::vector<Order> value;

            bool operator==(const Refund& other) const { return Equality::same(*this, other, &Refund::value); }
        };

        std::variant<None, Card, Split, Refund> value;

        bool operator==(const Payment&) const = default;
    };

    struct Order {
        bool paid;
        Size size;
        std::string name;
        std::vector<std::uint8_t> photo;
        std::optional<double> price;
        std::vector<std::string> tags;
        std::set<std::int32_t> codes;
        std::map<std::string, std::int64_t> stock;
        Result<std::string, Size> outcome;
        std::chrono::year_month_day day;
        std::chrono::microseconds time;
        Uuid id;
        Payment payment;
        std::vector<Order> parts;

        bool operator==(const Order& other) const { return Equality::same(*this, other, &Order::paid, &Order::size, &Order::name, &Order::photo, &Order::price, &Order::tags, &Order::codes, &Order::stock, &Order::outcome, &Order::day, &Order::time, &Order::id, &Order::payment, &Order::parts); }
    };

    struct PaymentView {
        std::uint32_t tag;
        const void* value;
    };

    struct OrderView {
        std::uint8_t paid;
        std::int32_t size;
        polyglue_bytes_view name;
        polyglue_bytes_view photo;
        const double* price;
        polyglue_list tags;
        polyglue_list codes;
        polyglue_map stock;
        polyglue_result outcome;
        polyglue_date day;
        polyglue_time time;
        polyglue_uuid id;
        PaymentView payment;
        polyglue_list parts;
    };
};

}  // namespace polyglue::fuzz

template <>
struct polyglue::bridge::Enum<polyglue::fuzz::OrderValues::Size> : Values<polyglue::fuzz::OrderValues::Size::Small, polyglue::fuzz::OrderValues::Size::Large> {};

template <>
struct polyglue::bridge::Record<polyglue::fuzz::OrderValues::Order> : Members<&polyglue::fuzz::OrderValues::Order::paid, &polyglue::fuzz::OrderValues::Order::size, &polyglue::fuzz::OrderValues::Order::name, &polyglue::fuzz::OrderValues::Order::photo, &polyglue::fuzz::OrderValues::Order::price, &polyglue::fuzz::OrderValues::Order::tags, &polyglue::fuzz::OrderValues::Order::codes, &polyglue::fuzz::OrderValues::Order::stock, &polyglue::fuzz::OrderValues::Order::outcome, &polyglue::fuzz::OrderValues::Order::day, &polyglue::fuzz::OrderValues::Order::time, &polyglue::fuzz::OrderValues::Order::id, &polyglue::fuzz::OrderValues::Order::payment, &polyglue::fuzz::OrderValues::Order::parts> {};

template <>
struct polyglue::c::Convert<polyglue::fuzz::OrderValues::Payment> : ConvertVariant<polyglue::fuzz::OrderValues::Payment, polyglue::fuzz::OrderValues::PaymentView> {};

template <>
struct polyglue::c::Convert<polyglue::fuzz::OrderValues::Order> : ConvertRecord<polyglue::fuzz::OrderValues::Order, polyglue::fuzz::OrderValues::OrderView, &polyglue::fuzz::OrderValues::OrderView::paid, &polyglue::fuzz::OrderValues::OrderView::size, &polyglue::fuzz::OrderValues::OrderView::name, &polyglue::fuzz::OrderValues::OrderView::photo, &polyglue::fuzz::OrderValues::OrderView::price, &polyglue::fuzz::OrderValues::OrderView::tags, &polyglue::fuzz::OrderValues::OrderView::codes, &polyglue::fuzz::OrderValues::OrderView::stock, &polyglue::fuzz::OrderValues::OrderView::outcome, &polyglue::fuzz::OrderValues::OrderView::day, &polyglue::fuzz::OrderValues::OrderView::time, &polyglue::fuzz::OrderValues::OrderView::id, &polyglue::fuzz::OrderValues::OrderView::payment, &polyglue::fuzz::OrderValues::OrderView::parts> {};

#endif
