#ifndef POLYGLUE_EXAMPLE_CPP_STATISTICS_HPP
#define POLYGLUE_EXAMPLE_CPP_STATISTICS_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "ledger.hpp"

namespace app::ledger {

// Returns the arrays and lists Java passes, so every element kind makes a round trip.
class CppStatistics final : public Statistics {
   public:
    Readings echo(Readings readings) override {
        return readings;
    }

    int64_t sum(std::vector<int64_t> values) override {
        int64_t total = 0;

        for (const auto value : values) {
            total += value;
        }

        return total;
    }

    std::vector<std::string> reversed(std::vector<std::string> values) override {
        return {values.rbegin(), values.rend()};
    }

    std::vector<uint8_t> shares(std::vector<Sharing> values) override {
        std::vector<uint8_t> counts;

        for (const auto value : values) {
            counts.push_back(static_cast<uint8_t>(value.bits() == 0 ? 0 : 255));
        }

        return counts;
    }
};

}  // namespace app::ledger

#endif
