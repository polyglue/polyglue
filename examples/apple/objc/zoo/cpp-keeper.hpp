#ifndef OBJC_ZOO_CPP_KEEPER_HPP
#define OBJC_ZOO_CPP_KEEPER_HPP

#include <zoo/Animal.hpp>
#include <zoo/Dog.hpp>
#include <zoo/Feeder.hpp>
#include <zoo/Keeper.hpp>
#include <zoo/NightFeeder.hpp>
#include <zoo/Resident.hpp>
#include <zoo/Shape.hpp>

#include <memory>
#include <string>

namespace fixture {

// A C++ keeper that receives animals and shapes through their base views and returns them through other views.
class CppKeeper final : public zoo::Keeper {
   public:
    std::string describe(std::shared_ptr<zoo::Animal> animal) override;
    std::string title(std::shared_ptr<zoo::Dog> dog) override;
    std::shared_ptr<zoo::Resident> adopt(std::shared_ptr<zoo::Animal> animal) override;
    std::shared_ptr<zoo::Animal> dog(std::string name) override;
    std::shared_ptr<zoo::Animal> cat(std::string name) override;
    double measure(std::shared_ptr<zoo::Shape> shape) override;
    std::shared_ptr<zoo::Shape> widest() override;
    bool isNightFeeder(std::shared_ptr<zoo::Feeder> feeder) override;
    std::shared_ptr<zoo::NightFeeder> nightFeeder() override;
    bool isAviary(std::shared_ptr<zoo::Resident> resident) override;
};

}  // namespace fixture

#endif
