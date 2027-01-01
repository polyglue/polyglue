#ifndef APP_MAPS_MEMORY_ROUTE_GUIDE_HPP
#define APP_MAPS_MEMORY_ROUTE_GUIDE_HPP

#include <cstdint>
#include <geo/Moved.hpp>
#include <geo/RouteGuide.hpp>
#include <geo/Span.hpp>
#include <utility>
#include <vector>

#include "stream-pump.hpp"

namespace app::maps {

// Reads and walks routes with the app's own GeoPoint and Distance.
class MemoryRouteGuide final : public geo::RouteGuide {
   public:
    geo::Span<GeoPoint> ends(std::vector<GeoPoint> route) override { return geo::Span<GeoPoint>{route.front(), route.back()}; }

    geo::Span<GeoPoint> reversed(geo::Span<GeoPoint> ends) override { return geo::Span<GeoPoint>{ends.end, ends.start}; }

    // Splits a distance before its last meters. A last leg longer than the total leaves a negative leg, which fails to convert.
    std::vector<Distance> legs(Distance total, double last) override { return {Distance(total.meters() - last), Distance(last)}; }

    Distance total(std::vector<Distance> legs) override {
        double meters = 0.0;

        for (const auto& leg : legs) {
            meters += leg.meters();
        }

        return Distance(meters);
    }

    // Asks the callback for the next point twice, with the distance walked so far.
    GeoPoint walk(GeoPoint start, geo::Moved moved) override { return moved(moved(start, Distance(100.0)), Distance(200.0)); }

    // Walks one degree north with each step.
    polyglue::StreamSource<GeoPoint> trail(GeoPoint start, std::int32_t steps) override {
        std::vector<GeoPoint> points;

        for (std::int32_t step = 1; step <= steps; ++step) {
            points.emplace_back(start.latitude() + step, start.longitude());
        }

        return StreamPump<GeoPoint>::start(std::move(points));
    }
};

}  // namespace app::maps

#endif
