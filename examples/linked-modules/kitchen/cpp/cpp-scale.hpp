#ifndef POLYGLUE_EXAMPLE_CPP_SCALE_HPP
#define POLYGLUE_EXAMPLE_CPP_SCALE_HPP

#include <pantry/Item.hpp>
#include <pantry/Scale.hpp>

namespace app::kitchen {

// A scale of the pantry module, implemented in C++ and handed to Kotlin through the kitchen module.
class CppScale final : public ::app::pantry::Scale {
   public:
    int32_t weigh(::app::pantry::Item item) override {
        return item.grams + static_cast<int32_t>(item.name.size());
    }
};

}  // namespace app::kitchen

#endif
