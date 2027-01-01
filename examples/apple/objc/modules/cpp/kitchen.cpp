#include "cpp-kitchen.hpp"

#include "cpp-oven-timer.hpp"
#include "cpp-scale.hpp"
#include "cpp-tare-scale.hpp"

#include <utility>

std::shared_ptr<app::kitchen::Kitchen> app::kitchen::Kitchen::create() {
    return std::make_shared<fixture::CppKitchen>();
}

namespace fixture {

::app::kitchen::Portion CppKitchen::cook(::app::kitchen::Portion portion) {
    portion.item.grams *= 2;
    portion.measure = portion.measure == ::app::pantry::Measure::Gram ? ::app::pantry::Measure::Piece : ::app::pantry::Measure::Gram;
    portion.diet = portion.diet | ::app::pantry::Diet::Gluten;

    if (!portion.extras.empty()) {
        portion.spare = portion.extras.front();
    }

    portion.extras.push_back(portion.item);
    return portion;
}

int32_t CppKitchen::weigh(std::shared_ptr<::app::pantry::Scale> scale, ::app::pantry::Item item) {
    return scale->weigh(std::move(item)) * 10;
}

std::shared_ptr<::app::pantry::Scale> CppKitchen::scale() {
    return std::make_shared<CppScale>();
}

::app::pantry::Tally<int32_t> CppKitchen::visit(::app::pantry::Tally<int32_t> score) {
    return {score.value, score.visits + 1};
}

::app::pantry::Tally<::app::kitchen::Portion> CppKitchen::recount(::app::pantry::Tally<::app::kitchen::Portion> tally) {
    return {tally.value, tally.visits + 1};
}

std::shared_ptr<::app::kitchen::TareScale> CppKitchen::tareScale() {
    return std::make_shared<CppTareScale>();
}

int32_t CppKitchen::tareOf(std::shared_ptr<::app::pantry::Scale> scale) {
    const auto tareScale = std::dynamic_pointer_cast<::app::kitchen::TareScale>(scale);
    return tareScale ? tareScale->tare() : -1;
}

std::shared_ptr<::app::pantry::Scale> CppKitchen::reweigh(std::shared_ptr<::app::pantry::Scale> scale) {
    return scale;
}

std::shared_ptr<::app::pantry::Timer> CppKitchen::timer() {
    return std::make_shared<CppOvenTimer>();
}

::app::pantry::Tally<std::shared_ptr<::app::pantry::Scale>> CppKitchen::relay(::app::pantry::Tally<std::shared_ptr<::app::pantry::Scale>> tally) {
    return {tally.value, tally.visits + 1};
}

::app::pantry::Tally<::polyglue::DataRef> CppKitchen::stamp(::app::pantry::Tally<::polyglue::DataRef> tally) {
    return {tally.value, tally.visits + 1};
}

::app::pantry::Tally<std::optional<::app::kitchen::Portion>> CppKitchen::latest(::app::pantry::Tally<std::vector<::app::kitchen::Portion>> history) {
    if (history.value.empty()) {
        return {std::nullopt, history.visits};
    }

    return {history.value.back(), history.visits};
}

}  // namespace fixture
