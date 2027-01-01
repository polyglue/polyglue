#ifndef APP_ATLAS_CPP_COMPASS_HPP
#define APP_ATLAS_CPP_COMPASS_HPP

#include <atlas/Compass.hpp>
#include <atlas/Place.hpp>
#include <atlas/Region.hpp>
#include <cstdint>

namespace app::atlas {

class CppCompass final : public Compass {
   public:
    int32_t heading(Place place) override {
        return place.region == Region::South ? 180 : 0;
    }
};

}  // namespace app::atlas

#endif
