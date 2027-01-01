#ifndef APP_MAPS_DISTANCE_HPP
#define APP_MAPS_DISTANCE_HPP

namespace app::maps {

// The distance in meters the app already uses, which PolyGlue never generates.
class Distance {
   public:
    explicit Distance(double meters) : storedMeters(meters) {}

    double meters() const { return storedMeters; }

   private:
    double storedMeters;
};

}  // namespace app::maps

#endif
