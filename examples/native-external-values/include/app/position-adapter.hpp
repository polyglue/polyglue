#ifndef APP_POSITION_ADAPTER_HPP
#define APP_POSITION_ADAPTER_HPP

#include <app/position.hpp>
#include <stdexcept>
#include <tour/PositionValue.hpp>

namespace app {

class PositionAdapter {
   public:
    static tour::PositionValue toRepresentation(const Position& value) { return {validated(value.latitude), value.longitude}; }

    static Position fromRepresentation(const tour::PositionValue& value) { return {validated(value.latitude), value.longitude}; }

   private:
    static double validated(double latitude) {
        if (latitude < -90.0 || latitude > 90.0) {
            throw std::out_of_range("The latitude is outside the map");
        }

        return latitude;
    }
};

}  // namespace app

#endif
