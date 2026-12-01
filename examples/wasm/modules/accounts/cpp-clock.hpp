#ifndef ACCOUNTS_CPP_CLOCK_HPP
#define ACCOUNTS_CPP_CLOCK_HPP

#include <app/domain/domain.hpp>
#include <cstdint>

namespace app::accounts {

// A C++ clock of the domain module that ticks once per call.
class CppClock final : public domain::Clock {
   public:
    int64_t now() override {
        return ++storedTicks;
    }

   private:
    int64_t storedTicks = 1000;
};

}  // namespace app::accounts

#endif
