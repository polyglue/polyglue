#include <zoo/Animal.hpp>
#include <zoo/Dog.hpp>
#include <zoo/Keeper.hpp>
#include <zoo/Resident.hpp>

#include <polyglue/service-registry.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace zoo::check {

class Dog final : public zoo::Dog {
   public:
    std::string name() override { return "Rex"; }
    std::string name(bool formal) override { return formal ? "Sir Rex" : name(); }
    int32_t legs() override { return 4; }
    std::string bark(int32_t times) override { return times == 2 ? "woof woof" : "woof"; }
};

class Cat final : public zoo::Animal {
   public:
    std::string name() override { return "Tom"; }
    int32_t legs() override { return 4; }
};

class Keeper final : public zoo::Keeper {
   public:
    std::string describe(std::shared_ptr<zoo::Animal> animal) override {
        const auto dog = std::dynamic_pointer_cast<zoo::Dog>(animal);
        const auto summary = animal->name() + ":" + std::to_string(animal->legs());
        return dog ? summary + ":" + dog->bark(1) : summary;
    }

    std::shared_ptr<zoo::Resident> adopt(std::shared_ptr<zoo::Animal> animal) override {
        adopted = animal;
        return animal;
    }

    std::shared_ptr<zoo::Animal> adopted;
};

}  // namespace zoo::check

using zoo::check::Dog;
using zoo::check::Cat;
using zoo::check::Keeper;

// A derived provider is reached through every inherited interface without a second registration, and a downcast succeeds only for an interface the implementation has.
int main() {
    const auto dogImplementation = std::make_shared<Dog>();
    const auto keeperImplementation = std::make_shared<Keeper>();
    polyglue::ServiceRegistry::set<zoo::Dog>(dogImplementation);
    polyglue::ServiceRegistry::set<zoo::Animal>(std::make_shared<Cat>());
    polyglue::ServiceRegistry::set<zoo::Keeper>(keeperImplementation);

    {
        const std::shared_ptr<zoo::Dog> rex = polyglue::ServiceRegistry::get<zoo::Dog>();
        const std::shared_ptr<zoo::Animal> tom = polyglue::ServiceRegistry::get<zoo::Animal>();
        const auto keeper = polyglue::ServiceRegistry::get<zoo::Keeper>();
        CHECK(rex->name() == "Rex" && rex->legs() == 4 && rex->bark(2) == "woof woof");
        CHECK(rex->name(true) == "Sir Rex" && rex->name(false) == "Rex");

        CHECK(keeper->describe(rex) == "Rex:4:woof");
        CHECK(keeper->describe(tom) == "Tom:4");

        CHECK(keeper->adopt(dogImplementation) == dogImplementation && keeperImplementation->adopted == dogImplementation);
        CHECK(keeper->adopt(rex) == rex && keeperImplementation->adopted == rex);

        // A Resident reference to the Dog service still casts down to Dog, and a Cat behind the Animal service does not.
        const std::shared_ptr<zoo::Resident> resident = rex;
        const auto downcast = std::dynamic_pointer_cast<zoo::Dog>(resident);
        CHECK(downcast && downcast->bark(1) == "woof");
        CHECK(std::dynamic_pointer_cast<zoo::Animal>(resident) && !std::dynamic_pointer_cast<zoo::Dog>(tom));
    }

    polyglue::ServiceRegistry::clear<zoo::Keeper>();
    polyglue::ServiceRegistry::clear<zoo::Animal>();
    polyglue::ServiceRegistry::clear<zoo::Dog>();
    std::puts("C++ inheritance passed");
}
