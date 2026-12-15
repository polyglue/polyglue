#ifndef ACCOUNTS_CPP_COUNTDOWN_TIMER_HPP
#define ACCOUNTS_CPP_COUNTDOWN_TIMER_HPP

#include <app/accounts/accounts.hpp>
#include <cstdint>

namespace app::accounts {

// A countdown only C++ makes. JavaScript calls it through the domain timer it inherits.
class CppCountdownTimer final : public CountdownTimer {
   public:
    int32_t seconds() override { return 90; }
    int32_t remaining() override { return 220; }
};

}  // namespace app::accounts

#endif
