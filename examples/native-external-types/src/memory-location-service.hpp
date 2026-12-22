#ifndef APP_MAPS_MEMORY_LOCATION_SERVICE_HPP
#define APP_MAPS_MEMORY_LOCATION_SERVICE_HPP

#include <polyglue/async-completion.hpp>

#include "geo.hpp"

namespace app::maps {

// Moves north by the given meters, so a long move leaves the map and its result fails to convert.
class MemoryLocationService final : public geo::LocationService::Provider {
   public:
    GeoPoint current() override { return storedPoint; }

    GeoPoint move(GeoPoint point, double meters) override {
        storedPoint = GeoPoint(point.latitude() + meters / 111000.0, point.longitude());
        return storedPoint;
    }

    void last(polyglue::Completion<GeoPoint> completion) override { (void)completion.complete(storedPoint); }

   private:
    GeoPoint storedPoint{-23.5, -46.6};
};

}  // namespace app::maps

#endif
