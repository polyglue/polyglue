#include <app/calculator/calculator.hpp>

#include <cstdio>
#include <cstdlib>
#include <memory>

// This consumer reaches the generated API only through the module's umbrella header.
class Adder final : public calculator::Calculator {
   public:
    calculator::Answer sum(calculator::Operands input) override { return {static_cast<int64_t>(input.leftValue) + input.rightValue, input.rightValue >= 0, 0.5F, 0.25}; }
    void reset() override {}
};

int main() {
    pg_token context{};
    pg_token owner{};
    std::unique_ptr<calculator::Calculator> provider = std::make_unique<Adder>();

    if (pg_context_open(&context) != PG_OK || calculator::Calculator::bind(context, provider, &owner) != PG_OK) {
        return EXIT_FAILURE;
    }

    const auto answer = calculator::Calculator::connect(owner)->sum({20, 22});
    const auto passed = answer.value == 42 && answer.nonnegativeRight;
    const auto closed = pg_provider_release(owner) == PG_OK && pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK;
    std::puts(passed && closed ? "Umbrella header passed" : "Umbrella header failed");
    return passed && closed ? EXIT_SUCCESS : EXIT_FAILURE;
}
