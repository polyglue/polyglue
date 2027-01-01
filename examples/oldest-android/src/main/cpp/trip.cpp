#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <trips/Guide.hpp>
#include <trips/Leg.hpp>
#include <trips/Trip.hpp>
#include <trips/TripListener.hpp>

namespace trips::example {

// Adds the legs of a trip and tells the app about each one.
class CppTrip final : public trips::Trip {
   public:
    double add(trips::Leg leg, std::shared_ptr<trips::TripListener> listener) override {
        listener->onLeg(leg);
        storedTotal += leg.length;
        return storedTotal;
    }

    void total(polyglue::Completion<double> completion) override {
        completion.complete(storedTotal);
    }

    std::string greeting() override {
        return polyglue::ServiceRegistry::get<trips::Guide>()->welcome();
    }

   private:
    double storedTotal = 0;
};

}  // namespace trips::example

std::shared_ptr<trips::Trip> trips::Trip::create() {
    return std::make_shared<trips::example::CppTrip>();
}
