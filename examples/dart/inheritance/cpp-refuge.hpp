#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "cpp-dog.hpp"
#include "cpp-tag.hpp"
#include "cpp-turtle.hpp"
#include "refuge.hpp"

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
        const auto dog = Dog::cast(animal);
        const auto sound = dog == nullptr ? std::string("quiet") : dog->bark(1);
        return animal->name() + " has " + std::to_string(animal->legs()) + " legs and is " + sound;
    }

    std::string greet(std::shared_ptr<Visitor> visitor) override {
        const auto volunteer = Volunteer::cast(visitor);

        if (volunteer == nullptr) {
            return "hello " + visitor->nickname();
        }

        return "thanks " + visitor->nickname() + " for " + std::to_string(volunteer->hours()) + " hours";
    }
};

}  // namespace refuge
