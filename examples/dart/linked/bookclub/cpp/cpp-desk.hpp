#ifndef POLYGLUE_EXAMPLE_CPP_DESK_HPP
#define POLYGLUE_EXAMPLE_CPP_DESK_HPP

#include <bookclub/Critic.hpp>
#include <bookclub/Desk.hpp>
#include <bookclub/Label.hpp>
#include <bookclub/LabeledCrate.hpp>
#include <bookclub/Loan.hpp>
#include <bookclub/Tally.hpp>
#include <memory>
#include <optional>
#include <shelf/Book.hpp>
#include <shelf/Count.hpp>
#include <shelf/Genre.hpp>
#include <shelf/Lamp.hpp>
#include <shelf/Mark.hpp>
#include <shelf/Reader.hpp>
#include <utility>
#include <vector>

#include "cpp-reading-lamp.hpp"

namespace app::bookclub {

// The desk receives and returns the records, enums, flags and interfaces of the shelf module.
class CppDesk final : public Desk {
   public:
    Loan lend(Loan loan) override {
        loan.book.pages *= 2;
        loan.genre = loan.genre == ::app::shelf::Genre::Novel ? ::app::shelf::Genre::Poetry : ::app::shelf::Genre::Novel;
        loan.marks = loan.marks | ::app::shelf::Mark::Rare;

        if (!loan.extras.empty()) {
            loan.spare = loan.extras.front();
        }

        loan.extras.push_back(loan.book);
        return loan;
    }

    int32_t read(std::shared_ptr<::app::shelf::Reader> reader, ::app::shelf::Book book) override {
        return reader->read(std::move(book)) * 10;
    }

    Label label(::app::shelf::Book book) override {
        return Label{std::move(book.title), book.pages};
    }

    Tally<int32_t> tally(std::vector<Tally<int32_t>> counts) override {
        Tally<int32_t> total{0, 0};

        for (const auto& count : counts) {
            total.item += count.item;
            total.count += count.count;
        }

        return total;
    }

    app::shelf::Count<int32_t> visit(app::shelf::Count<int32_t> score) override {
        return {score.value, score.visits + 1};
    }

    app::shelf::Count<Loan> recount(app::shelf::Count<Loan> loans) override {
        return {loans.value, loans.visits + 1};
    }

    app::shelf::Count<std::shared_ptr<Desk>> relay(app::shelf::Count<std::shared_ptr<Desk>> tally) override {
        return {tally.value, tally.visits + 1};
    }

    app::shelf::Count<polyglue::DataRef> stamp(app::shelf::Count<polyglue::DataRef> tally) override {
        return {tally.value, tally.visits + 1};
    }

    app::shelf::Count<std::optional<Loan>> latest(app::shelf::Count<std::vector<Loan>> history) override {
        if (history.value.empty()) {
            return {std::nullopt, history.visits};
        }

        return {history.value.back(), history.visits};
    }

    // A reader of the shelf module casts to the critic of this module only when its provider advertises it.
    int32_t starsOf(std::shared_ptr<::app::shelf::Reader> reader) override {
        const auto critic = std::dynamic_pointer_cast<Critic>(reader);
        return critic ? critic->stars() : -1;
    }

    std::shared_ptr<LabeledCrate> keep(std::shared_ptr<LabeledCrate> crate) override {
        return crate;
    }

    std::shared_ptr<::app::shelf::Lamp> lamp() override {
        return std::make_shared<CppReadingLamp>();
    }
};

}  // namespace app::bookclub

#endif
