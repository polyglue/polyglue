#ifndef APP_MAPS_DISTANCE_ADAPTER_HPP
#define APP_MAPS_DISTANCE_ADAPTER_HPP

#include <app/maps/distance.hpp>
#include <cmath>
#include <stdexcept>

namespace app::maps {

// Converts between the app's Distance and the meters that cross languages, and rejects a negative distance in both directions.
class DistanceAdapter {
   public:
    static double toRepresentation(const Distance& value) { return validated(value.meters()); }

    static Distance fromRepresentation(double value) { return Distance(validated(value)); }

   private:
    static double validated(double meters) {
        if (!std::isfinite(meters) || meters < 0.0) {
            throw std::invalid_argument("The distance is negative");
        }

        return meters;
    }
};

}  // namespace app::maps

#endif
