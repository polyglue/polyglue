#ifndef POLYGLUE_EXAMPLE_CPP_NIGHT_FEEDER_HPP
#define POLYGLUE_EXAMPLE_CPP_NIGHT_FEEDER_HPP

#include <cstdint>
#include <polyglue/async-completion.hpp>
#include <string>

#include "shelter.hpp"

namespace app::shelter {

// A night feeder only C++ makes. Its provider also answers the feeding it inherits from the feeder.
class CppNightFeeder final : public NightFeeder::Provider {
   public:
    void feed(int32_t grams, polyglue::Completion<int32_t> completion) override {
        (void)completion.complete(grams * 2);
    }

    void lamp(polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::string("on"));
    }

    int32_t shift() override {
        return 3;
    }
};

}  // namespace app::shelter

#endif
