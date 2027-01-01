#ifndef POLYGLUE_EXAMPLE_CPP_DOG_HPP
#define POLYGLUE_EXAMPLE_CPP_DOG_HPP

#include <cstdint>
#include <ledger/Dog.hpp>
#include <string>
#include <utility>

namespace app::ledger {

// A C++ dog that Java reaches through every interface it inherits.
class CppDog final : public Dog {
   public:
    explicit CppDog(std::string name) : storedName(std::move(name)) {}

    std::string name() override {
        return storedName;
    }

    std::string name(bool formal) override {
        return formal ? "Sir " + storedName : storedName;
    }

    int32_t legs() override {
        return 4;
    }

    std::string bark(int32_t times) override {
        std::string text;

        for (int32_t index = 0; index < times; ++index) {
            text += index == 0 ? "woof" : " woof";
        }

        return text;
    }

   private:
    std::string storedName;
};

}  // namespace app::ledger

#endif
