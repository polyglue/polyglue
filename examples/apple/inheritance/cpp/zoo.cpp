#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <zoo/Animal.hpp>
#include <zoo/Aviary.hpp>
#include <zoo/Dog.hpp>
#include <zoo/Feeder.hpp>
#include <zoo/Keeper.hpp>
#include <zoo/NightFeeder.hpp>
#include <zoo/Resident.hpp>
#include <zoo/Shape.hpp>
#include <zoo/Square.hpp>

#include "cpp-night-feeder.hpp"

namespace app::zoo::example {

class CppDog final : public app::zoo::Dog {
   public:
    std::string name() override {
        return "rex";
    }

    std::string name(bool formal) override {
        return formal ? "Sir rex" : name();
    }

    int32_t legs() override {
        return 4;
    }

    std::string bark(int32_t times) override {
        std::string sound;

        for (int32_t index = 0; index < times; ++index) {
            sound += index == 0 ? "woof" : " woof";
        }

        return sound;
    }
};

class CppShape final : public app::zoo::Shape {
   public:
    explicit CppShape(int32_t value) : storedArea(value) {}

    int32_t area() override {
        return storedArea;
    }

   private:
    int32_t storedArea;
};

class CppSquare final : public app::zoo::Square {
   public:
    explicit CppSquare(int32_t value) : storedSide(value) {}

    int32_t area() override {
        return storedSide * storedSide;
    }

    int32_t side() override {
        return storedSide;
    }

   private:
    int32_t storedSide;
};

// Reads animals through the base interface and hands references back unchanged, so the receiving language decides their most derived view.
class CppKeeper final : public app::zoo::Keeper {
   public:
    std::string describe(std::shared_ptr<app::zoo::Animal> animal) override {
        return animal->name() + " has " + std::to_string(animal->legs()) + " legs";
    }

    std::string title(std::shared_ptr<app::zoo::Animal> animal) override {
        return animal->name(true);
    }

    std::shared_ptr<app::zoo::Resident> adopt(std::shared_ptr<app::zoo::Resident> resident) override {
        return resident;
    }

    std::shared_ptr<app::zoo::Resident> favorite() override {
        return std::make_shared<CppDog>();
    }

    std::shared_ptr<app::zoo::Dog> dog() override {
        return std::make_shared<CppDog>();
    }

    bool isNightFeeder(std::shared_ptr<app::zoo::Feeder> feeder) override {
        return std::dynamic_pointer_cast<app::zoo::NightFeeder>(feeder) != nullptr;
    }

    std::shared_ptr<app::zoo::NightFeeder> nightFeeder() override {
        return std::make_shared<CppNightFeeder>();
    }

    bool isAviary(std::shared_ptr<app::zoo::Resident> resident) override {
        return std::dynamic_pointer_cast<app::zoo::Aviary>(resident) != nullptr;
    }
};

}  // namespace app::zoo::example

namespace app::zoo {

std::shared_ptr<Keeper> Keeper::create() {
    return std::make_shared<example::CppKeeper>();
}

std::shared_ptr<Shape> Shape::square(int32_t side) {
    return std::make_shared<example::CppSquare>(side);
}

std::shared_ptr<Shape> Shape::plain(int32_t area) {
    return std::make_shared<example::CppShape>(area);
}

}  // namespace app::zoo
