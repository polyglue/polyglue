#ifndef OBJC_MODULES_CPP_KITCHEN_HPP
#define OBJC_MODULES_CPP_KITCHEN_HPP

#include <kitchen/Kitchen.hpp>
#include <kitchen/Portion.hpp>
#include <kitchen/TareScale.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace fixture {

// The kitchen receives and returns the records, enums, flags and interfaces of the pantry module.
class CppKitchen final : public ::app::kitchen::Kitchen {
   public:
    ::app::kitchen::Portion cook(::app::kitchen::Portion portion) override;
    int32_t weigh(std::shared_ptr<::app::pantry::Scale> scale, ::app::pantry::Item item) override;
    std::shared_ptr<::app::pantry::Scale> scale() override;
    ::app::pantry::Tally<int32_t> visit(::app::pantry::Tally<int32_t> score) override;
    ::app::pantry::Tally<::app::kitchen::Portion> recount(::app::pantry::Tally<::app::kitchen::Portion> tally) override;
    ::app::pantry::Tally<std::shared_ptr<::app::pantry::Scale>> relay(::app::pantry::Tally<std::shared_ptr<::app::pantry::Scale>> tally) override;
    ::app::pantry::Tally<::polyglue::DataRef> stamp(::app::pantry::Tally<::polyglue::DataRef> tally) override;
    ::app::pantry::Tally<std::optional<::app::kitchen::Portion>> latest(::app::pantry::Tally<std::vector<::app::kitchen::Portion>> history) override;
    std::shared_ptr<::app::kitchen::TareScale> tareScale() override;
    int32_t tareOf(std::shared_ptr<::app::pantry::Scale> scale) override;
    std::shared_ptr<::app::pantry::Scale> reweigh(std::shared_ptr<::app::pantry::Scale> scale) override;
    std::shared_ptr<::app::pantry::Timer> timer() override;
};

}  // namespace fixture

#endif
