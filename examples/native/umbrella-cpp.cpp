#include <app/calculator/calculator.hpp>

#include <cstdio>
#include <cstdlib>
#include <memory>

namespace calculator::check {

// This consumer reaches the generated API only through the module's umbrella header.
class Adder final : public calculator::Calculator {
   public:
    calculator::Answer sum(calculator::Operands input) override { return {static_cast<int64_t>(input.leftValue) + input.rightValue, input.rightValue >= 0, 0.5F, 0.25}; }
    void reset() override {}
};

}  // namespace calculator::check

using calculator::check::Adder;

int main() {
    polyglue_token context{};
    polyglue_token owner{};
    std::unique_ptr<calculator::Calculator> provider = std::make_unique<Adder>();

    if (polyglue_context_open(&context) != POLYGLUE_OK || calculator::Calculator::bind(context, provider, &owner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    const auto answer = calculator::Calculator::connect(owner)->sum({20, 22});
    const auto passed = answer.value == 42 && answer.nonnegativeRight;
    const auto closed = polyglue_provider_release(owner) == POLYGLUE_OK && polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK;
    std::puts(passed && closed ? "Umbrella header passed" : "Umbrella header failed");
    return passed && closed ? EXIT_SUCCESS : EXIT_FAILURE;
}
