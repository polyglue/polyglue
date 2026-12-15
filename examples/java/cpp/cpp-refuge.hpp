#ifndef POLYGLUE_EXAMPLE_CPP_REFUGE_HPP
#define POLYGLUE_EXAMPLE_CPP_REFUGE_HPP

#include <memory>
#include <string>
#include <utility>

#include "cpp-dog.hpp"
#include "cpp-instant-payout.hpp"
#include "cpp-turtle.hpp"
#include "ledger.hpp"

namespace app::ledger {

// Hands out residents as the root interface, calls animals through their base interface and casts the visitors Java implements down to volunteers.
class CppRefuge final : public Refuge {
   public:
    std::shared_ptr<Resident> admit(std::string name, bool barks) override {
        if (barks) {
            return std::make_shared<CppDog>(std::move(name));
        }

        return std::make_shared<CppTurtle>(std::move(name));
    }

    bool isDonor(std::shared_ptr<Visitor> visitor) override {
        return Donor::cast(visitor) != nullptr;
    }

    bool isInstant(std::shared_ptr<Payout> payout) override {
        return InstantPayout::cast(payout) != nullptr;
    }

    std::shared_ptr<InstantPayout> instantPayout() override {
        return InstantPayout::wrap(std::make_shared<CppInstantPayout>());
    }

    std::string describe(std::shared_ptr<Animal> animal) override {
        const auto dog = Dog::cast(animal);
        const auto sound = dog == nullptr ? std::string("quiet") : dog->bark(1);
        return animal->name() + " has " + std::to_string(animal->legs()) + " legs and is " + sound;
    }

    std::string greet(std::shared_ptr<Visitor> visitor) override {
        const auto volunteer = Volunteer::cast(visitor);

        if (volunteer == nullptr) {
            return "hello " + visitor->nickname();
        }

        return "thanks " + volunteer->nickname(true) + " for " + std::to_string(volunteer->hours()) + " hours";
    }
};

}  // namespace app::ledger

#endif
