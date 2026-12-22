#ifndef APP_MAPS_MEMORY_LOCATION_SERVICE_HPP
#define APP_MAPS_MEMORY_LOCATION_SERVICE_HPP

#include <polyglue/async-completion.hpp>
#include <string>
#include <utility>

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

    geo::Stop stop(std::string name) override { return geo::Stop{std::move(name), storedPoint}; }

    // A stop in the southern half of the map is a place, and any other stop finds nothing.
    geo::Found visit(geo::Stop stop) override {
        if (stop.point.latitude() < 0.0) {
            return geo::Found{geo::Found::Place{stop.point}};
        }

        return geo::Found{geo::Found::Nothing{}};
    }

   private:
    GeoPoint storedPoint{-23.5, -46.6};
};

}  // namespace app::maps

#endif
