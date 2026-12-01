#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <stdexcept>
#include <string_view>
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

// The C++ calculator and then the C calculator take the service slot, and the other language calls each one there.
int main() {
    const auto key = polyglue_calculator_interface_calculator_service_key();
    unsigned destructions = 0;
    const auto implementation = std::make_shared<calculator::CalculatorImplementation>(destructions);
    polyglue::ServiceRegistry::set<calculator::Calculator>(implementation);

    polyglue_token cppTicket{};

    if (polyglue_service_get(key, &cppTicket) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    check_c_consumer(cppTicket);

    if (implementation->resets != 1 || polyglue_provider_release(cppTicket) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    polyglue_token context{};
    polyglue_token cTicket{};

    if (polyglue_runtime_context(&context) != POLYGLUE_OK || bind_c_fixture(context, &destructions, &cTicket) != POLYGLUE_OK || polyglue_service_set(key, cTicket) != POLYGLUE_OK || polyglue_provider_release(cTicket) != POLYGLUE_OK) {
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
