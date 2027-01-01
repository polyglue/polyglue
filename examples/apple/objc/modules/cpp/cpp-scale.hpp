#ifndef OBJC_MODULES_CPP_SCALE_HPP
#define OBJC_MODULES_CPP_SCALE_HPP

#include <pantry/Item.hpp>
#include <pantry/Scale.hpp>

#include <cstdint>

namespace fixture {

// A scale of the pantry module, implemented in C++ and handed to Objective-C through the kitchen module.
class CppScale final : public ::app::pantry::Scale {
   public:
    int32_t weigh(::app::pantry::Item item) override {
        return item.grams + static_cast<int32_t>(item.name.size());
    }
};

}  // namespace fixture

#endif
