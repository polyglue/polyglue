#ifndef POLYGLUE_EXAMPLE_CPP_STATISTICS_HPP
#define POLYGLUE_EXAMPLE_CPP_STATISTICS_HPP

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ledger.hpp"

namespace app::ledger {

// Returns the arrays and lists Java passes, so every element kind makes a round trip.
class CppStatistics final : public Statistics {
   public:
    Readings echo(Readings readings) override {
        return readings;
    }

    int64_t sum(std::vector<int64_t> values) override {
        int64_t total = 0;

        for (const auto value : values) {
            total += value;
        }

        return total;
    }

    std::vector<std::string> reversed(std::vector<std::string> values) override {
        return {values.rbegin(), values.rend()};
    }

    std::vector<uint8_t> shares(std::vector<Sharing> values) override {
        std::vector<uint8_t> counts;

        for (const auto value : values) {
            counts.push_back(static_cast<uint8_t>(value.bits() == 0 ? 0 : 255));
        }

        return counts;
    }

    Inventory count(Inventory inventory) override {
        return inventory;
    }

    std::map<std::string, uint32_t> tally(std::vector<std::string> words) override {
        std::map<std::string, uint32_t> counts;

        for (const auto& word : words) {
            ++counts[word];
        }

        return counts;
    }

    std::set<int64_t> unique(std::set<int64_t> values) override {
        return values;
    }

    // A card payment succeeds with the same payment, and a blocked card is declined with a typed error.
    polyglue::Result<Payment, Decline> settle(Payment payment) override {
        const auto* card = std::get_if<Payment::Card>(&payment.value);

        if (card != nullptr && card->value == "blocked") {
            return polyglue::Result<Payment, Decline>::failure(Decline::Blocked);
        }

        return polyglue::Result<Payment, Decline>::success(std::move(payment));
    }

    Page<std::string> echoPage(Page<std::string> page) override {
        return page;
    }

    Agenda reverse(Agenda agenda) override {
        std::ranges::reverse(agenda.days);
        std::ranges::reverse(agenda.starts);
        std::ranges::reverse(agenda.lengths);
        std::ranges::reverse(agenda.ids);
        std::ranges::reverse(agenda.groups);
        std::ranges::reverse(agenda.tables);
        return agenda;
    }

    int32_t countMembers(MemberPage page) override {
        return static_cast<int32_t>(page.items.size()) * 100 + page.total;
    }

    polyglue::Result<void, std::string> cancel(int32_t id) override {
        if (id < 0) {
            return polyglue::Result<void, std::string>::failure("unknown payment");
        }

        return polyglue::Result<void, std::string>::success();
    }
};

}  // namespace app::ledger

#endif
