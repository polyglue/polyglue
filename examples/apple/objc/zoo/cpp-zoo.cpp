#include "cpp-cat.hpp"
#include "cpp-dog.hpp"
#include "cpp-keeper.hpp"
#include "cpp-square.hpp"

#include <string>
#include <utility>

namespace fixture {

// The keeper casts the animal to a dog through the same provider, so an Objective-C dog barks when it arrives as an animal.
std::string CppKeeper::describe(std::shared_ptr<objc_zoo::Animal> animal) {
    const auto dog = objc_zoo::Dog::cast(animal);
    const auto sound = dog ? " " + dog->bark(2) : std::string();
    return animal->name() + " has " + std::to_string(animal->legs()) + " legs" + sound;
}

std::shared_ptr<objc_zoo::Resident> CppKeeper::adopt(std::shared_ptr<objc_zoo::Animal> animal) {
    return animal;
}

std::shared_ptr<objc_zoo::Animal> CppKeeper::dog(std::string name) {
    return std::make_shared<CppDog>(std::move(name));
}

std::shared_ptr<objc_zoo::Animal> CppKeeper::cat(std::string name) {
    return std::make_shared<CppCat>(std::move(name));
}

double CppKeeper::measure(std::shared_ptr<objc_zoo::Shape> shape) {
    const auto square = objc_zoo::Square::cast(shape);
    return shape->area() + (square ? square->side() : 0.0);
}

std::shared_ptr<objc_zoo::Shape> CppKeeper::widest() {
    return std::make_shared<CppSquare>(3.0);
}

}  // namespace fixture

std::shared_ptr<objc_zoo::Keeper> objc_zoo::Keeper::create() {
    return std::make_shared<fixture::CppKeeper>();
}

std::shared_ptr<objc_zoo::Square> objc_zoo::Square::create(double side) {
    return std::make_shared<fixture::CppSquare>(side);
}
