#ifndef OBJC_ZOO_CPP_KEEPER_HPP
#define OBJC_ZOO_CPP_KEEPER_HPP

#include <objc-zoo.hpp>

#include <memory>
#include <string>

namespace fixture {

// A C++ keeper that receives animals and shapes through their base views and returns them through other views.
class CppKeeper final : public objc_zoo::Keeper {
   public:
    std::string describe(std::shared_ptr<objc_zoo::Animal> animal) override;
    std::string title(std::shared_ptr<objc_zoo::Dog> dog) override;
    std::shared_ptr<objc_zoo::Resident> adopt(std::shared_ptr<objc_zoo::Animal> animal) override;
    std::shared_ptr<objc_zoo::Animal> dog(std::string name) override;
    std::shared_ptr<objc_zoo::Animal> cat(std::string name) override;
    double measure(std::shared_ptr<objc_zoo::Shape> shape) override;
    std::shared_ptr<objc_zoo::Shape> widest() override;
    bool isNightFeeder(std::shared_ptr<objc_zoo::Feeder> feeder) override;
    std::shared_ptr<objc_zoo::NightFeeder> nightFeeder() override;
    bool isAviary(std::shared_ptr<objc_zoo::Resident> resident) override;
};

}  // namespace fixture

#endif
