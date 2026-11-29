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
    explicit CalculatorImplementation(unsigned& destructions) : destructions_(destructions) {}
    ~CalculatorImplementation() override { ++destructions_; }

    Answer sum(Operands input) override {
        if (input.leftValue < 0) {
            throw std::domain_error("Negative operands are rejected");
        }

        return {static_cast<std::int64_t>(input.leftValue) + input.rightValue, input.rightValue >= 0, -0.0f, std::numeric_limits<double>::denorm_min()};
    }

    void reset() override { ++resets; }

    unsigned resets = 0;

   private:
    unsigned& destructions_;
};

}  // namespace calculator

int main() {
    pg_token context{};
    pg_token cpp_ticket{};
    pg_token c_ticket{};
    unsigned destructions = 0;
    auto implementation = std::make_unique<calculator::CalculatorImplementation>(destructions);
    const auto* observed_implementation = implementation.get();
    std::unique_ptr<calculator::Calculator> cpp_provider = std::move(implementation);

    if (pg_context_open(&context) != PG_OK || calculator::Calculator::bind(context, cpp_provider, &cpp_ticket) != PG_OK || cpp_provider) {
        return EXIT_FAILURE;
    }

    check_c_consumer(cpp_ticket);

    if (observed_implementation->resets != 1 || pg_provider_release(cpp_ticket) != PG_OK || destructions != 1) {
        return EXIT_FAILURE;
    }

    if (bind_c_fixture(context, &destructions, &c_ticket) != PG_OK) {
        return EXIT_FAILURE;
    }

    auto proxy = calculator::Calculator::connect(c_ticket);

    if (pg_provider_release(c_ticket) != PG_OK || proxy->sum({35, 7}).value != 42) {
        return EXIT_FAILURE;
    }

    proxy->reset();
    try {
        (void)proxy->sum({-1, 0});
        return EXIT_FAILURE;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != PG_PROVIDER_FAILED) {
            return EXIT_FAILURE;
        }
    }

    if (pg_context_close(context) != PG_DRAIN_PENDING || destructions != 1) {
        return EXIT_FAILURE;
    }

    proxy.reset();
    return destructions == 2 && pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
