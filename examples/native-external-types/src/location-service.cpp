#include <cstdint>
#include <geo/Compass.hpp>
#include <geo/Courier.hpp>
#include <geo/LocationService.hpp>
#include <geo/MarkerBoard.hpp>
#include <geo/RouteGuide.hpp>
#include <geo/Trip.hpp>
#include <geo/TripPlanner.hpp>
#include <memory>
#include <polyglue/async.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <vector>

#include "memory-location-service.hpp"
#include "memory-marker-board.hpp"
#include "memory-route-guide.hpp"
#include "planned-odometer.hpp"

std::shared_ptr<geo::LocationService> geo::LocationService::create() {
    return std::make_shared<app::maps::MemoryLocationService>();
}

std::shared_ptr<geo::RouteGuide> geo::RouteGuide::create() {
    return std::make_shared<app::maps::MemoryRouteGuide>();
}

std::shared_ptr<geo::MarkerBoard> geo::MarkerBoard::create() {
    return std::make_shared<app::maps::MemoryMarkerBoard>();
}

std::vector<geo::Trip> geo::TripPlanner::plan(double meters) {
    const app::maps::Distance length(meters);
    return {Trip{length, std::make_shared<app::maps::PlannedOdometer>()}, Trip{length, std::make_shared<app::maps::PlannedOdometer>()}};
}

void geo::TripPlanner::start(double meters, polyglue::Completion<Trip> completion) {
    (void)completion.complete(Trip{app::maps::Distance(meters), std::make_shared<app::maps::PlannedOdometer>()});
}

std::string geo::TripPlanner::heading() {
    return polyglue::ServiceRegistry::get<geo::Compass>()->heading();
}

std::int32_t geo::TripPlanner::odometers() {
    return app::maps::PlannedOdometer::alive();
}

std::string geo::TripPlanner::send(std::shared_ptr<Courier> courier, double meters) {
    try {
        (void)courier->deliver(app::maps::Distance(meters)).get();
        return "";
    } catch (const polyglue::RuntimeError& error) {
        return error.details().operation() + "|" + error.details().phase() + "|" + error.details().message();
    }
}
