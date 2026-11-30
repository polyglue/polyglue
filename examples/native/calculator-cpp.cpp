#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <stdexcept>
#include <utility>

#include "calculator-fixture.h"
#include "polyglue-native.hpp"

namespace calculator {

class CalculatorImplementation final : public Calculator {
   public:
    explicit CalculatorImplementation(unsigned& destructions) : storedDestructions(destructions) {}
    ~CalculatorImplementation() override { ++storedDestructions; }

    Answer sum(Operands input) override {
        if (input.leftValue < 0) {
            throw std::domain_error("Negative operands are rejected");
        }

        return {static_cast<std::int64_t>(input.leftValue) + input.rightValue, input.rightValue >= 0, -0.0f, std::numeric_limits<double>::denorm_min()};
    }

    void reset() override { ++resets; }

    unsigned resets = 0;

   private:
    unsigned& storedDestructions;
};

}  // namespace calculator

int main() {
    polyglue_token context{};
    polyglue_token cpp_ticket{};
    polyglue_token c_ticket{};
    unsigned destructions = 0;
    auto implementation = std::make_unique<calculator::CalculatorImplementation>(destructions);
    const auto* observed_implementation = implementation.get();
    std::unique_ptr<calculator::Calculator> cpp_provider = std::move(implementation);

    if (polyglue_context_open(&context) != POLYGLUE_OK || calculator::Calculator::bind(context, cpp_provider, &cpp_ticket) != POLYGLUE_OK || cpp_provider) {
        return EXIT_FAILURE;
    }

    check_c_consumer(cpp_ticket);

    if (observed_implementation->resets != 1 || polyglue_provider_release(cpp_ticket) != POLYGLUE_OK || destructions != 1) {
        return EXIT_FAILURE;
    }

    if (bind_c_fixture(context, &destructions, &c_ticket) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    auto proxy = calculator::Calculator::connect(c_ticket);

    if (polyglue_provider_release(c_ticket) != POLYGLUE_OK || proxy->sum({35, 7}).value != 42) {
        return EXIT_FAILURE;
    }

    proxy->reset();
    try {
        (void)proxy->sum({-1, 0});
        return EXIT_FAILURE;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != POLYGLUE_PROVIDER_FAILED) {
            return EXIT_FAILURE;
        }
    }

    if (polyglue_context_close(context) != POLYGLUE_DRAIN_PENDING || destructions != 1) {
        return EXIT_FAILURE;
    }

    proxy.reset();
    return destructions == 2 && polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
