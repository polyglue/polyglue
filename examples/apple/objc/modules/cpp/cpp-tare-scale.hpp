#ifndef OBJC_MODULES_CPP_TARE_SCALE_HPP
#define OBJC_MODULES_CPP_TARE_SCALE_HPP

#include <kitchen/TareScale.hpp>

#include <cstdint>

namespace fixture {

// A tare scale only C++ makes. It inherits the pantry scale, so Objective-C receives it as a scale and casts it back.
class CppTareScale final : public ::app::kitchen::TareScale {
   public:
    int32_t weigh(::app::pantry::Item item) override { return item.grams - 7; }
    int32_t tare() override { return 7; }
};

}  // namespace fixture

#endif
