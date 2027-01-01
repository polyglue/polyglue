#ifndef POLYGLUE_EXAMPLE_CPP_TURTLE_HPP
#define POLYGLUE_EXAMPLE_CPP_TURTLE_HPP

#include <cstdint>
#include <ledger/Animal.hpp>
#include <ledger/Dog.hpp>
#include <string>
#include <utility>

namespace app::ledger {

// A C++ animal that is not a dog, so a cast to Dog finds nothing.
class CppTurtle final : public Animal {
   public:
    explicit CppTurtle(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

    int32_t legs() override {
        return 4;
    }

   private:
    std::string storedName;
};

}  // namespace app::ledger

#endif
