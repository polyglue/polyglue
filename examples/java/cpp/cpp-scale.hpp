#ifndef POLYGLUE_EXAMPLE_CPP_SCALE_HPP
#define POLYGLUE_EXAMPLE_CPP_SCALE_HPP

#include <cstdint>
#include <pantry/Item.hpp>
#include <pantry/Scale.hpp>

namespace app::ledger {

// A scale of the pantry module, implemented in C++ and handed to Java through the ledger module.
class CppScale final : public ::app::pantry::Scale {
   public:
    std::int32_t weigh(::app::pantry::Item item) override {
        return item.grams + static_cast<std::int32_t>(item.name.size());
    }
};

}  // namespace app::ledger

#endif
