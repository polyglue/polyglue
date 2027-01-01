#ifndef LEDGER_CPP_LIVE_FEED_HPP
#define LEDGER_CPP_LIVE_FEED_HPP

#include <cstdint>
#include <ledger/LiveFeed.hpp>

namespace app::ledger {

// A live feed only C++ makes. C# calls it through the rates feed it inherits.
class CppLiveFeed final : public LiveFeed {
   public:
    int32_t latency() override { return 90; }
    int32_t ticks() override { return 220; }
};

}  // namespace app::ledger

#endif
