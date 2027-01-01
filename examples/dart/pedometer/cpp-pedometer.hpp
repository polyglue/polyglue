#pragma once

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <pedometer/Day.hpp>
#include <pedometer/Pedometer.hpp>
#include <pedometer/Stride.hpp>
#include <vector>

namespace pedometer {

// Counts steps with exact 64-bit values, so Dart can check the int and BigInt boundaries.
class CppPedometer final : public Pedometer {
   public:
    int64_t add(int64_t steps) override {
        storedTotal += steps;
        return storedTotal;
    }

    int64_t lowest() override {
        return std::numeric_limits<int64_t>::min();
    }

    uint64_t serial() override {
        return std::numeric_limits<uint64_t>::max();
    }

    int64_t total(std::vector<int64_t> days) override {
        int64_t sum = 0;

        for (const auto day : days) {
            sum += day;
        }

        return sum;
    }

    std::optional<int64_t> best(std::vector<int64_t> days) override {
        std::optional<int64_t> best;

        for (const auto day : days) {
            if (!best || day > *best) {
                best = day;
            }
        }

        return best;
    }

    Day today() override {
        return Day{std::numeric_limits<int64_t>::max(), std::numeric_limits<uint64_t>::max() - 1};
    }

    int64_t measure(std::shared_ptr<Stride> stride, int64_t meters) override {
        return stride->length(meters);
    }

   private:
    int64_t storedTotal = 0;
};

}  // namespace pedometer
