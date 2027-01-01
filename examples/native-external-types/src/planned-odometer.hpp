#ifndef APP_MAPS_PLANNED_ODOMETER_HPP
#define APP_MAPS_PLANNED_ODOMETER_HPP

#include <atomic>
#include <cstdint>
#include <geo/Odometer.hpp>

namespace app::maps {

// The odometer of a planned trip, which counts how many of them are alive.
class PlannedOdometer final : public geo::Odometer {
   public:
    PlannedOdometer() { ++storedAlive; }
    ~PlannedOdometer() override { --storedAlive; }

    PlannedOdometer(const PlannedOdometer&) = delete;
    PlannedOdometer& operator=(const PlannedOdometer&) = delete;

    static std::int32_t alive() { return storedAlive.load(); }

    Distance add(Distance walked) override {
        storedTotal = Distance(storedTotal.meters() + walked.meters());
        return storedTotal;
    }

   private:
    static inline std::atomic<std::int32_t> storedAlive{0};
    Distance storedTotal{0.0};
};

}  // namespace app::maps

#endif
