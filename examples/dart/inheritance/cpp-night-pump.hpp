#pragma once

#include <cstdint>
#include <polyglue/async-completion.hpp>
#include <string>

#include "refuge.hpp"

namespace refuge {

// A night pump only C++ makes. Its provider also answers the pumping it inherits from the pump.
class CppNightPump final : public NightPump::Provider {
   public:
    void pump(int32_t liters, polyglue::Completion<int32_t> completion) override {
        (void)completion.complete(liters * 2);
    }

    void glow(polyglue::Completion<std::string> completion) override {
        (void)completion.complete(std::string("on"));
    }

    int32_t shift() override {
        return 3;
    }
};

}  // namespace refuge
