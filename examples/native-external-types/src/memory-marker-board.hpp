#ifndef APP_MAPS_MEMORY_MARKER_BOARD_HPP
#define APP_MAPS_MEMORY_MARKER_BOARD_HPP

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/async-completion.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/status.hpp>
#include <string>
#include <utility>
#include <vector>

#include "errand.hpp"
#include "geo.hpp"
#include "stream-pump.hpp"

namespace app::maps {

// Keeps the app's markers in the order they were placed.
class MemoryMarkerBoard final : public geo::MarkerBoard::Provider {
   public:
    using TourPump = StreamPump<Marker, geo::detail::StreamGeoMarkerCodec>;

    Marker place(Marker marker) override {
        const std::lock_guard lock(storedMutex);
        storedMarkers.push_back(marker);
        return marker;
    }

    Marker landmark(std::string title) override {
        const auto taps = std::make_shared<std::atomic<std::int32_t>>(0);

        // clang-format off
        return Marker(std::move(title), [taps] { return ++*taps; });
        // clang-format on
    }

    std::optional<Marker> find(std::string title) override {
        for (const auto& marker : placed()) {
            if (marker.title() == title) {
                return marker;
            }
        }

        return std::nullopt;
    }

    // A tap runs code of the marker's owner, so no lock is held here.
    std::int32_t tapAll(std::vector<Marker> markers) override {
        std::int32_t taps = 0;

        for (const auto& marker : markers) {
            taps += marker.tap();
        }

        return taps;
    }

    geo::Pin pin(Marker marker, GeoPoint point) override { return geo::Pin{std::move(marker), point}; }

    Marker unpin(geo::Pin pin) override { return pin.marker; }

    Marker pickWith(std::shared_ptr<geo::MarkerPicker> picker) override { return picker->pick(placed()); }

    Marker dress(geo::Dress dress) override { return dress(placed().back()); }

    void order(std::shared_ptr<geo::MarkerPicker> picker, std::string title, polyglue::Completion<Marker> completion) override { deliver(std::move(picker), std::move(title), std::move(completion)); }

    void last(polyglue::Completion<Marker> completion) override {
        const auto markers = placed();

        if (markers.empty()) {
            (void)completion.fail(polyglue::Status::InvalidState, "The board has no marker");
            return;
        }

        (void)completion.complete(markers.back());
    }

    TourPump::Source tour() override { return TourPump::start(placed()); }

    void clear() override {
        std::vector<Marker> removed;
        const std::lock_guard lock(storedMutex);
        removed.swap(storedMarkers);
    }

   private:
    static Errand deliver(std::shared_ptr<geo::MarkerPicker> picker, std::string title, polyglue::Completion<Marker> completion) {
        try {
            (void)completion.complete(co_await picker->create(std::move(title)));
        } catch (const polyglue::RuntimeError& error) {
            (void)completion.fail(error.status(), error.what());
        }
    }

    std::vector<Marker> placed() {
        const std::lock_guard lock(storedMutex);
        return storedMarkers;
    }

    std::mutex storedMutex;
    std::vector<Marker> storedMarkers;
};

}  // namespace app::maps

#endif
