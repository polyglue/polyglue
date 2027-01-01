#include <cstdint>
#include <string>
#include <weather/Report.hpp>
#include <weather/Weather.hpp>

#include "station.hpp"

// Describes the weather of a city, or fails with a message the caller receives in its error details.
void weather::Weather::forecast(std::string city, std::int32_t days, polyglue::Completion<std::string> completion) {
    if (days <= 0) {
        (void)completion.fail(polyglue::Status::InvalidArgument, "days must be positive");
        return;
    }

    (void)completion.complete(city + ": sunny for " + std::to_string(days) + " days, update " + std::to_string(weather::app::Station::updates()));
}

// Adds the temperature of one more day to a report.
void weather::Weather::extend(weather::Report report, std::int32_t temperature, polyglue::Completion<weather::Report> completion) {
    report.temperatures.push_back(temperature);
    (void)completion.complete(report);
}

// Downloads new weather data and finishes the operation.
void weather::Weather::refresh(polyglue::Completion<void> completion) {
    weather::app::Station::update();
    (void)completion.complete();
}
