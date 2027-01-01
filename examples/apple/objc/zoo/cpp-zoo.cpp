#include "cpp-cat.hpp"
#include "cpp-dog.hpp"
#include "cpp-keeper.hpp"
#include "cpp-night-feeder.hpp"
#include "cpp-square.hpp"

#include <string>
#include <utility>
#include <zoo/Aviary.hpp>

namespace fixture {

// The keeper casts the animal to a dog through the same provider, so an Objective-C dog barks when it arrives as an animal.
std::string CppKeeper::describe(std::shared_ptr<zoo::Animal> animal) {
    const auto dog = std::dynamic_pointer_cast<zoo::Dog>(animal);
    const auto sound = dog ? " " + dog->bark(2) : std::string();
    return animal->name() + " has " + std::to_string(animal->legs()) + " legs" + sound;
}

std::string CppKeeper::title(std::shared_ptr<zoo::Dog> dog) {
    return dog->name(true);
}

std::shared_ptr<zoo::Resident> CppKeeper::adopt(std::shared_ptr<zoo::Animal> animal) {
    return animal;
}

std::shared_ptr<zoo::Animal> CppKeeper::dog(std::string name) {
    return std::make_shared<CppDog>(std::move(name));
}

std::shared_ptr<zoo::Animal> CppKeeper::cat(std::string name) {
    return std::make_shared<CppCat>(std::move(name));
}

double CppKeeper::measure(std::shared_ptr<zoo::Shape> shape) {
    const auto square = std::dynamic_pointer_cast<zoo::Square>(shape);
    return shape->area() + (square ? square->side() : 0.0);
}

std::shared_ptr<zoo::Shape> CppKeeper::widest() {
    return std::make_shared<CppSquare>(3.0);
}

bool CppKeeper::isNightFeeder(std::shared_ptr<zoo::Feeder> feeder) {
    return std::dynamic_pointer_cast<zoo::NightFeeder>(feeder) != nullptr;
}

std::shared_ptr<zoo::NightFeeder> CppKeeper::nightFeeder() {
    return std::make_shared<CppNightFeeder>();
}

bool CppKeeper::isAviary(std::shared_ptr<zoo::Resident> resident) {
    return std::dynamic_pointer_cast<zoo::Aviary>(resident) != nullptr;
}

}  // namespace fixture

std::shared_ptr<zoo::Keeper> zoo::Keeper::create() {
    return std::make_shared<fixture::CppKeeper>();
}

std::shared_ptr<zoo::Square> zoo::Square::create(double side) {
    return std::make_shared<fixture::CppSquare>(side);
}
