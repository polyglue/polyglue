#include <cstdlib>
#include <iostream>
#include <polyglue/runtime-error.hpp>
#include <string_view>
#include <weather/Gauge.hpp>
#include <weather/Report.hpp>
#include <weather/Units.hpp>
#include <weather/Weather.hpp>

#include "gauge.h"

namespace weather::check {

// Calls the static operations of Weather and Gauge from C++ through the process runtime.
class WeatherCheck {
   public:
    static int run() {
        weather::Weather::refresh().get();
        const auto forecast = weather::Weather::forecast("Lisbon", 3).get();

        if (forecast != "Lisbon: sunny for 3 days, update 1") {
            return fail("A static async operation returns its result");
        }

        const auto extended = weather::Weather::extend({"Lisbon", {21, 23}}, 25).get();

        if (extended != weather::Report{"Lisbon", {21, 23, 25}}) {
            return fail("A static async operation takes and returns a record");
        }

        try {
            (void)weather::Weather::forecast("Lisbon", 0).get();
            return fail("A failed static async operation throws");
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::InvalidArgument) {
                return fail("A failed static async operation keeps its status");
            }
        }

        return gauge();
    }

   private:
    // C implements the static operations of Gauge, and C++ calls them like every other language.
    static int gauge() {
        const auto rain = weather::Gauge::create(2)->pour(3);

        if (rain != 5 || gauge_alive() != 0) {
            return fail("A static operation implemented in C creates an object that C++ releases");
        }

        if (weather::Gauge::total({"Lisbon", {21, 23}}) != 44) {
            return fail("A static operation implemented in C takes a record");
        }

        try {
            (void)weather::Gauge::total({"Lisbon", {}});
            return fail("A failed static operation implemented in C throws");
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::InvalidArgument || error.details().message() != "The report has no temperatures") {
                return fail("A failed static operation implemented in C keeps its status and message");
            }
        }

        if (weather::Units::millimeters(3) != 30) {
            return fail("C implements an interface that has only static operations");
        }

        if (weather::Gauge::expect(3).get() != 6) {
            return fail("An async static operation implemented in C returns its result");
        }

        try {
            (void)weather::Gauge::expect(0).get();
            return fail("A failed async static operation implemented in C throws");
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::InvalidArgument) {
                return fail("A failed async static operation implemented in C keeps its status");
            }
        }

        std::cout << "C++ static operations passed\n";
        return EXIT_SUCCESS;
    }

    static int fail(std::string_view message) {
        std::cerr << message << '\n';
        return EXIT_FAILURE;
    }
};

}  // namespace weather::check

int main() {
    return weather::check::WeatherCheck::run();
}
