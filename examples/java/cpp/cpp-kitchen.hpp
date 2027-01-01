#ifndef POLYGLUE_EXAMPLE_CPP_KITCHEN_HPP
#define POLYGLUE_EXAMPLE_CPP_KITCHEN_HPP

#include <ledger/ColdLarder.hpp>
#include <ledger/Kitchen.hpp>
#include <ledger/Portion.hpp>
#include <ledger/TareScale.hpp>
#include <memory>
#include <optional>
#include <pantry/Tally.hpp>
#include <utility>
#include <vector>

#include "cpp-oven-timer.hpp"
#include "cpp-scale.hpp"
#include "cpp-tare-scale.hpp"

namespace app::ledger {

// The kitchen receives and returns the records, enums, flags and interfaces of the pantry module.
class CppKitchen final : public Kitchen {
   public:
    Portion cook(Portion portion) override {
        portion.item.grams *= 2;
        portion.measure = portion.measure == ::app::pantry::Measure::Gram ? ::app::pantry::Measure::Piece : ::app::pantry::Measure::Gram;
        portion.diet = portion.diet | ::app::pantry::Diet::Gluten;

        if (!portion.extras.empty()) {
            portion.spare = portion.extras.front();
        }

        portion.extras.push_back(portion.item);
        return portion;
    }

    std::int32_t weigh(std::shared_ptr<::app::pantry::Scale> scale, ::app::pantry::Item item) override {
        return scale->weigh(std::move(item)) * 10;
    }

    std::shared_ptr<::app::pantry::Scale> scale() override {
        return std::make_shared<CppScale>();
    }

    std::vector<::app::pantry::Measure> swap(std::vector<::app::pantry::Measure> measures) override {
        for (auto& measure : measures) {
            measure = measure == ::app::pantry::Measure::Gram ? ::app::pantry::Measure::Piece : ::app::pantry::Measure::Gram;
        }

        return measures;
    }

    ::app::pantry::Tally<int32_t> visit(::app::pantry::Tally<int32_t> score) override {
        return {score.value, score.visits + 1};
    }

    ::app::pantry::Tally<Portion> recount(::app::pantry::Tally<Portion> tally) override {
        return {tally.value, tally.visits + 1};
    }

    ::app::pantry::Tally<std::shared_ptr<::app::pantry::Scale>> relay(::app::pantry::Tally<std::shared_ptr<::app::pantry::Scale>> tally) override {
        return {tally.value, tally.visits + 1};
    }

    ::app::pantry::Tally<::polyglue::DataRef> stamp(::app::pantry::Tally<::polyglue::DataRef> tally) override {
        return {tally.value, tally.visits + 1};
    }

    ::app::pantry::Tally<std::optional<Portion>> latest(::app::pantry::Tally<std::vector<Portion>> history) override {
        if (history.value.empty()) {
            return {std::nullopt, history.visits};
        }

        return {history.value.back(), history.visits};
    }

    std::shared_ptr<TareScale> tareScale() override {
        return std::make_shared<CppTareScale>();
    }

    std::int32_t tareOf(std::shared_ptr<::app::pantry::Scale> scale) override {
        const auto tareScale = std::dynamic_pointer_cast<TareScale>(scale);
        return tareScale ? tareScale->tare() : -1;
    }

    std::shared_ptr<::app::pantry::Scale> reweigh(std::shared_ptr<::app::pantry::Scale> scale) override {
        return scale;
    }

    std::shared_ptr<ColdLarder> keep(std::shared_ptr<ColdLarder> larder) override {
        return larder;
    }

    std::shared_ptr<::app::pantry::Timer> timer() override {
        return std::make_shared<CppOvenTimer>();
    }
};

}  // namespace app::ledger

#endif
