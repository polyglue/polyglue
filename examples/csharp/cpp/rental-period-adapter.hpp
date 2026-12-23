#ifndef APP_LEDGER_RENTAL_PERIOD_ADAPTER_HPP
#define APP_LEDGER_RENTAL_PERIOD_ADAPTER_HPP

#include <cstdint>

#include "rental-period.hpp"

namespace app::ledger {

// Converts a rental period to the days that cross languages. C++ accepts any number of days.
class RentalPeriodAdapter {
   public:
    static std::int32_t toRepresentation(const RentalPeriod& period) {
        return period.days;
    }

    static RentalPeriod fromRepresentation(std::int32_t days) {
        return RentalPeriod{days};
    }
};

}  // namespace app::ledger

#endif
