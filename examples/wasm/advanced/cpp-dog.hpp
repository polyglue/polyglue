#ifndef APP_ADVANCED_CPP_DOG_HPP
#define APP_ADVANCED_CPP_DOG_HPP

#include <advanced/Dog.hpp>
#include <advanced/Resident.hpp>
#include <cstdint>
#include <string>

namespace app::advanced::fixture {

// A C++ Dog that JavaScript first sees as a Resident reference and casts down.
class CppDog final : public Dog {
   public:
    std::string name() override {
        return "Rex";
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
};

}  // namespace app::advanced::fixture

#endif
