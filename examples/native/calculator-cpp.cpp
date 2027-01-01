#include <calculator/Answer.hpp>
#include <calculator/Calculator.hpp>
#include <calculator/Operands.hpp>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "calculator-handover.h"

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

// The C++ calculator and then the C calculator take the service slot, and the other language calls each one there.
int main() {
    unsigned destructions = 0;
    const auto implementation = std::make_shared<calculator::CalculatorImplementation>(destructions);
    polyglue::ServiceRegistry::set<calculator::Calculator>(implementation);

    if (check_c_calculator_caller() != 0 || implementation->resets != 1) {
        return EXIT_FAILURE;
    }

    if (set_c_calculator_service(&destructions) != 0) {
        return EXIT_FAILURE;
    }

    auto proxy = polyglue::ServiceRegistry::get<calculator::Calculator>();

    if (proxy->sum({35, 7}).value != 42) {
        return EXIT_FAILURE;
    }

    proxy->reset();

    try {
        (void)proxy->sum({-1, 0});
        return EXIT_FAILURE;
    } catch (const polyglue::RuntimeError& error) {
        // The C calculator published why it rejected the operands, and C++ reads it from the error.
        if (error.status() != polyglue::Status::ProviderFailed || error.details().operation() != "calculator.Calculator.sum" || std::string_view(error.what()) != "Negative operands are rejected") {
            return EXIT_FAILURE;
        }
    }

    // The slot released the C++ calculator when the C calculator replaced it, and clearing the slot releases the C calculator.
    if (implementation.use_count() != 1 || destructions != 0) {
        return EXIT_FAILURE;
    }

    proxy.reset();
    polyglue::ServiceRegistry::clear<calculator::Calculator>();
    return destructions == 1 ? EXIT_SUCCESS : EXIT_FAILURE;
}
