#ifndef APP_MAPS_MEMORY_LOCATION_SERVICE_HPP
#define APP_MAPS_MEMORY_LOCATION_SERVICE_HPP

#include <memory>
#include <optional>
#include <polyglue/async-completion.hpp>
#include <string>
#include <utility>
#include <vector>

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

    // The first point in the southern half of the map, if any.
    std::optional<GeoPoint> nearest(std::vector<GeoPoint> points) override {
        for (const auto& point : points) {
            if (point.latitude() < 0.0) {
                return point;
            }
        }

        return std::nullopt;
    }

    // Hands the point to the tracker and keeps the point the tracker returns.
    GeoPoint follow(std::shared_ptr<geo::Tracker> tracker, GeoPoint point) override {
        storedPoint = tracker->report(point);
        return storedPoint;
    }

   private:
    GeoPoint storedPoint{-23.5, -46.6};
};

}  // namespace app::maps

#endif
