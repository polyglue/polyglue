#include "polyglue-native.hpp"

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
        const auto dog = zoo::Dog::cast(animal);
        const auto summary = animal->name() + ":" + std::to_string(animal->legs());
        return dog ? summary + ":" + dog->bark(1) : summary;
    }

    std::shared_ptr<zoo::Named> adopt(std::shared_ptr<zoo::Animal> animal) override {
        adopted = animal;
        return animal;
    }

    std::shared_ptr<zoo::Animal> adopted;
};

class Providers {
   public:
    template <typename Interface, typename Implementation>
    static polyglue_token bind(polyglue_token context, std::unique_ptr<Implementation> implementation) {
        polyglue_token owner{};
        auto provider = std::unique_ptr<Interface>(std::move(implementation));
        CHECK(Interface::bind(context, provider, &owner) == POLYGLUE_OK);
        return owner;
    }
};

}  // namespace zoo::check

using zoo::check::Dog;
using zoo::check::Cat;
using zoo::check::Keeper;
using zoo::check::Providers;

// A derived provider is reached through every inherited interface without a second registration, and a downcast succeeds only for an advertised view.
int main() {
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto dogImplementation = std::make_unique<Dog>();
    const auto* original = dogImplementation.get();
    auto keeperImplementation = std::make_unique<Keeper>();
    const auto* keeperState = keeperImplementation.get();
    const auto dog = Providers::bind<zoo::Dog>(context, std::move(dogImplementation));
    const auto cat = Providers::bind<zoo::Animal>(context, std::make_unique<Cat>());
    const auto keeperOwner = Providers::bind<zoo::Keeper>(context, std::move(keeperImplementation));

    {
        const std::shared_ptr<zoo::Dog> rex = zoo::Dog::connect(dog);
        const std::shared_ptr<zoo::Animal> tom = zoo::Animal::connect(cat);
        const auto keeper = zoo::Keeper::connect(keeperOwner);
        CHECK(rex->name() == "Rex" && rex->legs() == 4 && rex->bark(2) == "woof woof");

        CHECK(keeper->describe(rex) == "Rex:4:woof");
        CHECK(keeper->describe(tom) == "Tom:4");

        const auto adopted = keeper->adopt(rex);
        CHECK(keeperState->adopted.get() == original && adopted.get() == original);

        const std::shared_ptr<zoo::Named> named = zoo::Animal::connect(dog);
        const auto downcast = zoo::Dog::cast(named);
        CHECK(downcast && downcast->bark(1) == "woof");
        CHECK(zoo::Animal::cast(named) && !zoo::Dog::cast(tom) && !zoo::Dog::cast(nullptr));
        CHECK(zoo::Dog::cast(std::make_shared<Cat>()) == nullptr);
    }

    CHECK(polyglue_provider_release(keeperOwner) == POLYGLUE_OK && polyglue_provider_release(cat) == POLYGLUE_OK && polyglue_provider_release(dog) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ inheritance passed");
}
