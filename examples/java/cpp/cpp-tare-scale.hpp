#ifndef POLYGLUE_EXAMPLE_CPP_TARE_SCALE_HPP
#define POLYGLUE_EXAMPLE_CPP_TARE_SCALE_HPP

#include <cstdint>
#include <ledger/TareScale.hpp>

namespace app::ledger {

// A tare scale only C++ makes. It inherits the pantry scale, so Java receives it as a scale and casts it back.
class CppTareScale final : public TareScale {
   public:
    int32_t weigh(::app::pantry::Item item) override { return item.grams - 7; }
    int32_t tare() override { return 7; }
};

}  // namespace app::ledger

#endif
