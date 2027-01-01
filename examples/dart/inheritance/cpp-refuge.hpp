#pragma once

#include <cstdint>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <refuge/Animal.hpp>
#include <refuge/Aviary.hpp>
#include <refuge/Dog.hpp>
#include <refuge/Feeder.hpp>
#include <refuge/NightFeeder.hpp>
#include <refuge/NightPump.hpp>
#include <refuge/Pump.hpp>
#include <refuge/Refuge.hpp>
#include <refuge/Resident.hpp>
#include <refuge/Visitor.hpp>
#include <refuge/Volunteer.hpp>
#include <string>
#include <utility>

#include "cpp-dog.hpp"
#include "cpp-night-pump.hpp"
#include "cpp-tag.hpp"
#include "cpp-turtle.hpp"

namespace refuge {

// Hands out residents as the root interface, calls animals through their base interface and casts the visitors Dart implements down to volunteers.
class CppRefuge final : public Refuge {
   public:
    std::shared_ptr<Resident> admit(std::string name, int32_t kind) override {
        if (kind == 2) {
            return std::make_shared<CppDog>(std::move(name));
        }

        if (kind == 1) {
            return std::make_shared<CppTurtle>(std::move(name));
        }

        return std::make_shared<CppTag>(std::move(name));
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

    bool isAviary(std::shared_ptr<Visitor> visitor) override {
        return std::dynamic_pointer_cast<Aviary>(visitor) != nullptr;
    }

    std::shared_ptr<NightPump> nightPump() override {
        return std::make_shared<CppNightPump>();
    }

    std::shared_ptr<Pump> pump() override {
        return nightPump();
    }

    int32_t nightShift() override {
        const auto feeder = std::dynamic_pointer_cast<NightFeeder>(polyglue::ServiceRegistry::get<Feeder>());
        return feeder == nullptr ? -1 : feeder->shift();
    }
};

}  // namespace refuge
