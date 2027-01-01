#ifndef LEDGER_CPP_SPOT_SOURCE_HPP
#define LEDGER_CPP_SPOT_SOURCE_HPP

#include <cstdint>
#include <ledger/SpotSource.hpp>
#include <string>
#include <utility>

namespace app::ledger {

// A spot source only C++ makes. It inherits the rates module's source, so C# receives it as a source and casts it back.
class CppSpotSource final : public SpotSource {
   public:
    app::rates::Rate current(std::string pair) override { return {std::move(pair), 1700, app::rates::Quote::Spot}; }
    int32_t spread() override { return 7; }
};

}  // namespace app::ledger

#endif
