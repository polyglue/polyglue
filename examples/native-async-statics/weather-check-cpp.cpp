#include <cstdlib>
#include <iostream>
#include <polyglue/runtime-error.hpp>
#include <string_view>
#include <weather.hpp>

namespace weather::check {

// Calls the static async operations of Weather from C++ through the process runtime.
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

        std::cout << "C++ static async operations passed\n";
        return EXIT_SUCCESS;
    }

   private:
    static int fail(std::string_view message) {
        std::cerr << message << '\n';
        return EXIT_FAILURE;
    }
};

}  // namespace weather::check

int main() {
    return weather::check::WeatherCheck::run();
}
