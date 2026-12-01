#ifndef OBJC_ZOO_CPP_KEEPER_HPP
#define OBJC_ZOO_CPP_KEEPER_HPP

#include <polyglue-native.hpp>

#include <memory>
#include <string>

namespace fixture {

// A C++ keeper that receives animals and shapes through their base views and returns them through other views.
class CppKeeper final : public objc_zoo::Keeper {
   public:
    std::string describe(std::shared_ptr<objc_zoo::Animal> animal) override;
    std::shared_ptr<objc_zoo::Named> adopt(std::shared_ptr<objc_zoo::Animal> animal) override;
    std::shared_ptr<objc_zoo::Animal> dog(std::string name) override;
    std::shared_ptr<objc_zoo::Animal> cat(std::string name) override;
    double measure(std::shared_ptr<objc_zoo::Shape> shape) override;
    std::shared_ptr<objc_zoo::Shape> widest() override;
};

}  // namespace fixture

#endif
