#ifndef POLYGLUE_EXAMPLE_CPP_OVEN_TIMER_HPP
#define POLYGLUE_EXAMPLE_CPP_OVEN_TIMER_HPP

#include <cstdint>
#include <kitchen/OvenTimer.hpp>

namespace app::kitchen {

// An oven timer only C++ makes. Kotlin calls it through the pantry timer it inherits.
class CppOvenTimer final : public OvenTimer {
   public:
    int32_t seconds() override { return 90; }
    int32_t degrees() override { return 220; }
};

}  // namespace app::kitchen

#endif
