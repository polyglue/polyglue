#ifndef APP_MAPS_MARKER_HANDLE_HPP
#define APP_MAPS_MARKER_HANDLE_HPP

#include <app/maps/marker.hpp>
#include <cstdint>
#include <geo/MarkerHandle.hpp>
#include <string>
#include <utility>

namespace app::maps {

// Lets other languages reach a marker of the app.
class MarkerHandle final : public geo::MarkerHandle {
   public:
    explicit MarkerHandle(Marker marker) : storedMarker(std::move(marker)) {}

    std::string title() override { return storedMarker.title(); }

    std::int32_t tap() override { return storedMarker.tap(); }

   private:
    Marker storedMarker;
};

}  // namespace app::maps

#endif
