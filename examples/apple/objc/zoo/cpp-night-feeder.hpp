#ifndef OBJC_ZOO_CPP_NIGHT_FEEDER_HPP
#define OBJC_ZOO_CPP_NIGHT_FEEDER_HPP

#include <objc-zoo.hpp>

#include <cstdint>
#include <polyglue/async-completion.hpp>
#include <string>

namespace fixture {

// A night feeder only C++ makes. Its provider also answers the feeding it inherits from the feeder.
class CppNightFeeder final : public objc_zoo::NightFeeder::Provider {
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

}  // namespace fixture

#endif
