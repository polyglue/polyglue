#ifndef APP_LEDGER_RENTAL_PERIOD_HPP
#define APP_LEDGER_RENTAL_PERIOD_HPP

#include <cstdint>

namespace app::ledger {

// How many days a rental lasts, which the app already uses and PolyGlue never generates.
struct RentalPeriod {
    std::int32_t days;
};

}  // namespace app::ledger

#endif
