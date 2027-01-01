#ifndef APP_MAPS_MARKER_HPP
#define APP_MAPS_MARKER_HPP

#include <cstdint>
#include <functional>
#include <string>
#include <utility>

namespace app::maps {

// The marker of a map the app already uses, which PolyGlue never generates. A tap runs the action of its owner, which returns how often the marker was tapped.
class Marker {
   public:
    using Action = std::function<std::int32_t()>;

    Marker(std::string title, Action onTap) : storedTitle(std::move(title)), storedOnTap(std::move(onTap)) {}

    const std::string& title() const { return storedTitle; }

    std::int32_t tap() const { return storedOnTap(); }

   private:
    std::string storedTitle;
    Action storedOnTap;
};

}  // namespace app::maps

#endif
