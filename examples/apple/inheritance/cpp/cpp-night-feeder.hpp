#ifndef POLYGLUE_EXAMPLE_ZOO_CPP_NIGHT_FEEDER_HPP
#define POLYGLUE_EXAMPLE_ZOO_CPP_NIGHT_FEEDER_HPP

#include <cstdint>
#include <polyglue/async.hpp>
#include <string>
#include <zoo/NightFeeder.hpp>

namespace app::zoo::example {

// A night feeder only C++ makes. Its provider also answers the feeding it inherits from the feeder.
class CppNightFeeder final : public app::zoo::NightFeeder {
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

}  // namespace app::zoo::example

#endif
