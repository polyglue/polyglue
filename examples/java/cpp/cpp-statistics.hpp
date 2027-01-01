#ifndef POLYGLUE_EXAMPLE_CPP_STATISTICS_HPP
#define POLYGLUE_EXAMPLE_CPP_STATISTICS_HPP

#include <algorithm>
#include <cstdint>
#include <ledger/Agenda.hpp>
#include <ledger/Decline.hpp>
#include <ledger/Inventory.hpp>
#include <ledger/MemberPage.hpp>
#include <ledger/Page.hpp>
#include <ledger/Payment.hpp>
#include <ledger/Readings.hpp>
#include <ledger/Sharing.hpp>
#include <ledger/Statistics.hpp>
#include <ledger/Verdict.hpp>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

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

    // A successful score gains one point and a successful note an exclamation mark, while each failure passes through unchanged and the history reverses.
    Verdict review(Verdict verdict) override {
        using Score = polyglue::Result<std::int32_t, Decline>;
        using Note = polyglue::Result<std::string, std::string>;
        const auto points = verdict.points.isSuccess() ? Score::success(verdict.points.value() + 1) : verdict.points;
        const auto note = verdict.note.isSuccess() ? Note::success(verdict.note.value() + "!") : verdict.note;
        std::ranges::reverse(verdict.history);
        return Verdict{points, note, std::move(verdict.history), std::move(verdict.pending)};
    }

    std::vector<polyglue::Result<std::int64_t, Decline>> repeat(std::optional<polyglue::Result<std::int64_t, Decline>> step) override {
        if (!step.has_value()) {
            return {};
        }

        return {*step, *step};
    }

    std::optional<polyglue::Result<std::int32_t, Decline>> pick(std::optional<polyglue::Result<std::int32_t, Decline>> score) override {
        if (!score.has_value() || !score->isSuccess()) {
            return score;
        }

        return polyglue::Result<std::int32_t, Decline>::success(score->value() * 2);
    }

    std::string close(polyglue::Result<void, std::string> done) override {
        return done.isSuccess() ? "done" : done.error();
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
