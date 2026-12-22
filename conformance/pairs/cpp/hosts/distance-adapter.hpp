#ifndef CONFORMANCE_PAIRS_HOSTS_DISTANCE_ADAPTER_HPP
#define CONFORMANCE_PAIRS_HOSTS_DISTANCE_ADAPTER_HPP

#include <hosts/distance.hpp>
#include <stdexcept>

namespace conformance::hosts {

// Converts between the distance of C++ and its meters, and rejects a negative distance in both directions.
class DistanceAdapter {
   public:
    static double toRepresentation(const Distance& value) { return validated(value.meters()); }

    static Distance fromRepresentation(double value) { return Distance(validated(value)); }

   private:
    static double validated(double meters) {
        if (meters < 0.0) {
            throw std::invalid_argument("The distance is negative");
        }

        return meters;
    }
};

}  // namespace conformance::hosts

#endif
