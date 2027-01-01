#pragma once

#include <cstdint>
#include <refuge/Animal.hpp>
#include <string>
#include <utility>

namespace refuge {

// A C++ animal that is not a dog, so Dart sees an animal and a cast to a dog finds nothing.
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

}  // namespace refuge
