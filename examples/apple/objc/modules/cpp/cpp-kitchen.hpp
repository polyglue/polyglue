#ifndef OBJC_MODULES_CPP_KITCHEN_HPP
#define OBJC_MODULES_CPP_KITCHEN_HPP

#include "kitchen.hpp"

#include <cstdint>
#include <memory>

namespace fixture {

// The kitchen receives and returns the records, enums, flags and interfaces of the pantry module.
class CppKitchen final : public ::app::kitchen::Kitchen {
   public:
    ::app::kitchen::Portion cook(::app::kitchen::Portion portion) override;
    int32_t weigh(std::shared_ptr<::app::pantry::Scale> scale, ::app::pantry::Item item) override;
    std::shared_ptr<::app::pantry::Scale> scale() override;
    ::app::pantry::Tally<int32_t> visit(::app::pantry::Tally<int32_t> score) override;
    ::app::pantry::Tally<::app::kitchen::Portion> recount(::app::pantry::Tally<::app::kitchen::Portion> tally) override;
};

}  // namespace fixture

#endif
