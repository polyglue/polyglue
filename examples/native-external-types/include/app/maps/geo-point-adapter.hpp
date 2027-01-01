#ifndef APP_MAPS_GEO_POINT_ADAPTER_HPP
#define APP_MAPS_GEO_POINT_ADAPTER_HPP

#include <app/maps/geo-point.hpp>
#include <cmath>
#include <geo/GeoPointValue.hpp>
#include <stdexcept>

namespace app::maps {

// Converts between the app's GeoPoint and the GeoPointValue that crosses languages, and rejects a point outside the map in both directions.
class GeoPointAdapter {
   public:
    static geo::GeoPointValue toRepresentation(const GeoPoint& value) {
        validate(value.latitude(), value.longitude());
        return geo::GeoPointValue{value.latitude(), value.longitude()};
    }

    static GeoPoint fromRepresentation(const geo::GeoPointValue& value) {
        validate(value.latitude, value.longitude);
        return GeoPoint(value.latitude, value.longitude);
    }

   private:
    static void validate(double latitude, double longitude) {
        if (!std::isfinite(latitude) || latitude < -90.0 || latitude > 90.0 || !std::isfinite(longitude) || longitude < -180.0 || longitude > 180.0) {
            throw std::invalid_argument("The point is outside the map");
        }
    }
};

}  // namespace app::maps

#endif
