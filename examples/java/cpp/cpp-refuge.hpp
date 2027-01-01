#ifndef POLYGLUE_EXAMPLE_CPP_REFUGE_HPP
#define POLYGLUE_EXAMPLE_CPP_REFUGE_HPP

#include <ledger/Animal.hpp>
#include <ledger/Dog.hpp>
#include <ledger/Donor.hpp>
#include <ledger/InstantPayout.hpp>
#include <ledger/Payout.hpp>
#include <ledger/Refuge.hpp>
#include <ledger/Resident.hpp>
#include <ledger/Visitor.hpp>
#include <ledger/Volunteer.hpp>
#include <memory>
#include <string>
#include <utility>

#include "cpp-dog.hpp"
#include "cpp-instant-payout.hpp"
#include "cpp-turtle.hpp"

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
        return std::dynamic_pointer_cast<Donor>(visitor) != nullptr;
    }

    bool isInstant(std::shared_ptr<Payout> payout) override {
        return std::dynamic_pointer_cast<InstantPayout>(payout) != nullptr;
    }

    std::shared_ptr<InstantPayout> instantPayout() override {
        return std::make_shared<CppInstantPayout>();
    }

    std::string describe(std::shared_ptr<Animal> animal) override {
        const auto dog = std::dynamic_pointer_cast<Dog>(animal);
        const auto sound = dog == nullptr ? std::string("quiet") : dog->bark(1);
        return animal->name() + " has " + std::to_string(animal->legs()) + " legs and is " + sound;
    }

    std::string greet(std::shared_ptr<Visitor> visitor) override {
        const auto volunteer = std::dynamic_pointer_cast<Volunteer>(visitor);

        if (volunteer == nullptr) {
            return "hello " + visitor->nickname();
        }

        return "thanks " + volunteer->nickname(true) + " for " + std::to_string(volunteer->hours()) + " hours";
    }
};

}  // namespace app::ledger

#endif
