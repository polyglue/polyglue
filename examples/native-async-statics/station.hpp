#ifndef POLYGLUE_EXAMPLE_STATION_HPP
#define POLYGLUE_EXAMPLE_STATION_HPP

#include <atomic>
#include <cstdint>

namespace weather::app {

// Counts the weather data downloads, so a forecast can name the update it comes from.
class Station {
   public:
    static void update() noexcept {
        storedUpdates.fetch_add(1);
    }

    static std::int32_t updates() noexcept {
        return storedUpdates.load();
    }

   private:
    static inline std::atomic<std::int32_t> storedUpdates{0};
};

}  // namespace weather::app

#endif
