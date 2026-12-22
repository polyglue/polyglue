#include <memory>

#include "geo.hpp"
#include "memory-location-service.hpp"

std::shared_ptr<geo::LocationService> geo::LocationService::create() {
    return LocationService::wrap(std::make_shared<app::maps::MemoryLocationService>());
}
