#include "calculator-interop.h"

#include <calculator/Answer.hpp>
#include <calculator/Calculator.hpp>
#include <calculator/Operands.hpp>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-guard.hpp>
#include <polyglue/status.hpp>
#include <stdexcept>
#include <thread>

namespace calculator {

using polyglue::Status;

class NativeCalculator final : public Calculator {
   public:
    Answer sum(Operands input) override {
        if (input.leftValue < 0) {
            throw std::domain_error("Negative operands are rejected");
        }

        const bool nonnegative = input.rightValue >= 0;
        const float ratio = nonnegative ? -0.0f : std::numeric_limits<float>::infinity();
        const double precision = nonnegative ? std::numeric_limits<double>::denorm_min() : std::numeric_limits<double>::quiet_NaN();
        return {static_cast<std::int64_t>(input.leftValue) + input.rightValue, nonnegative, ratio, precision};
    }

    void reset() override {}
};

// Checks a calculator implemented in another language from a thread that language did not create.
class CalculatorChecks {
   public:
    static Status verifyOnOtherThread(const std::shared_ptr<Calculator>& calculator) {
        Status result = Status::InternalError;
        // clang-format off
        std::thread caller([&] {
            result = polyglue::StatusGuard::run([&] { return verify(*calculator); });
        });
        // clang-format on
        caller.join();
        return result;
    }

   private:
    static Status verify(Calculator& calculator) {
        const auto response = calculator.sum({INT32_MAX, 23});
        const auto special = calculator.sum({10, -1});

        if (response.value != INT64_C(2147483670) || !response.nonnegativeRight || !std::signbit(response.ratio) || response.precision != std::numeric_limits<double>::denorm_min() || special.nonnegativeRight || !std::isinf(special.ratio) || !std::isnan(special.precision)) {
            return Status::InternalError;
        }

        calculator.reset();

        try {
            (void)calculator.sum({-1, 0});
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == Status::ProviderFailed ? Status::Ok : Status::InternalError;
        }

        return Status::InternalError;
    }
};

// Sets and checks the calculator service, each reporting its outcome as a status.
class CalculatorService {
   public:
    static Status setService() {
        // clang-format off
        return polyglue::StatusGuard::run([] {
            polyglue::ServiceRegistry::set<Calculator>(std::make_shared<NativeCalculator>());
        });
        // clang-format on
    }

    static Status verify() {
        // clang-format off
        return polyglue::StatusGuard::run([] {
            return CalculatorChecks::verifyOnOtherThread(polyglue::ServiceRegistry::get<Calculator>());
        });
        // clang-format on
    }
};

}  // namespace calculator

extern "C" polyglue_status set_cpp_calculator_service(void) {
    return calculator::CalculatorService::setService();
}

extern "C" polyglue_status verify_calculator_service(void) {
    return calculator::CalculatorService::verify();
}
