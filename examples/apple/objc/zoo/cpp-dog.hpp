#ifndef OBJC_ZOO_CPP_DOG_HPP
#define OBJC_ZOO_CPP_DOG_HPP

#include <objc-zoo.hpp>

#include <string>
#include <utility>

namespace fixture {

// A C++ dog that Objective-C receives as an animal and casts back to a dog.
class CppDog final : public objc_zoo::Dog {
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
        std::string sound;

        for (int32_t index = 0; index < times; ++index) {
            sound += "woof";
        }

        return sound;
    }

   private:
    std::string storedName;
};

}  // namespace fixture

#endif
