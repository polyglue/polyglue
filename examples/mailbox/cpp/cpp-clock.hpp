#ifndef MAILBOX_CPP_CLOCK_HPP
#define MAILBOX_CPP_CLOCK_HPP

#include <polyglue-native.hpp>

#include <cstdint>

namespace app::mailbox {

class CppClock final : public Clock {
   public:
    int32_t ticks() override {
        return ++storedTicks;
    }

   private:
    int32_t storedTicks = 0;
};

}  // namespace app::mailbox

#endif
