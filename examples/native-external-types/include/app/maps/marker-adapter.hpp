#ifndef APP_MAPS_MARKER_ADAPTER_HPP
#define APP_MAPS_MARKER_ADAPTER_HPP

#include <app/maps/marker-handle.hpp>
#include <app/maps/marker.hpp>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace app::maps {

// Converts between the app's Marker and the interface other languages tap it through, and rejects a marker without a title in both directions.
class MarkerAdapter {
   public:
    static std::shared_ptr<geo::MarkerHandle> toRepresentation(const Marker& value) {
        (void)validated(value.title());
        return std::make_shared<MarkerHandle>(value);
    }

    static Marker fromRepresentation(const std::shared_ptr<geo::MarkerHandle>& value) {
        auto title = validated(value->title());

        // clang-format off
        return Marker(std::move(title), [value] { return value->tap(); });
        // clang-format on
    }

   private:
    static std::string validated(std::string title) {
        if (title.empty()) {
            throw std::invalid_argument("The marker has no title");
        }

        return title;
    }
};

}  // namespace app::maps

#endif
