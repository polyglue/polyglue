#ifndef OBJC_MODULES_CPP_OVEN_TIMER_HPP
#define OBJC_MODULES_CPP_OVEN_TIMER_HPP

#include <kitchen/OvenTimer.hpp>

#include <cstdint>

namespace fixture {

// An oven timer only C++ makes. Objective-C calls it through the pantry timer class it subclasses.
class CppOvenTimer final : public ::app::kitchen::OvenTimer {
   public:
    int32_t seconds() override { return 90; }
    int32_t degrees() override { return 220; }
};

}  // namespace fixture

#endif
