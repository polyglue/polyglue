#ifndef APP_MAPS_GEO_POINT_HPP
#define APP_MAPS_GEO_POINT_HPP

namespace app::maps {

// The map point the app already uses, which PolyGlue never generates.
class GeoPoint {
   public:
    GeoPoint(double latitude, double longitude) : storedLatitude(latitude), storedLongitude(longitude) {}

    double latitude() const { return storedLatitude; }

    double longitude() const { return storedLongitude; }

   private:
    double storedLatitude;
    double storedLongitude;
};

}  // namespace app::maps

#endif
