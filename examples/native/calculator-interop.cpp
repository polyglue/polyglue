#include "calculator-interop.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <stdexcept>
#include <thread>

#include "polyglue-native.hpp"

namespace calculator {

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

}  // namespace calculator

extern "C" polyglue_status bind_cpp_calculator(polyglue_token context, polyglue_token* owner) {
    try {
        std::unique_ptr<calculator::Calculator> provider = std::make_unique<calculator::NativeCalculator>();
        return calculator::Calculator::bind(context, provider, owner);
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

namespace calculator {

// Checks a calculator implemented in another language from a thread that language did not create.
class CalculatorChecks {
   public:
    static polyglue_status verifyOnOtherThread(const std::shared_ptr<Calculator>& calculator) {
        polyglue_status result = POLYGLUE_INTERNAL_ERROR;
        // clang-format off
        std::thread caller([&] {
            result = verify(*calculator);
        });
        // clang-format on
        caller.join();
        return result;
    }

   private:
    static polyglue_status verify(Calculator& calculator) {
        try {
            const auto response = calculator.sum({INT32_MAX, 23});
            const auto special = calculator.sum({10, -1});

            if (response.value != INT64_C(2147483670) || !response.nonnegativeRight || !std::signbit(response.ratio) || response.precision != std::numeric_limits<double>::denorm_min() || special.nonnegativeRight || !std::isinf(special.ratio) || !std::isnan(special.precision)) {
                return POLYGLUE_INTERNAL_ERROR;
            }

            calculator.reset();

            try {
                (void)calculator.sum({-1, 0});
            } catch (const polyglue::RuntimeError& error) {
                return error.status() == polyglue::Status::ProviderFailed ? POLYGLUE_OK : POLYGLUE_INTERNAL_ERROR;
            }

            return POLYGLUE_INTERNAL_ERROR;
        } catch (const polyglue::RuntimeError& error) {
            return polyglue::StatusCode::code(error.status());
        } catch (...) {
            return POLYGLUE_INTERNAL_ERROR;
        }
    }
};

}  // namespace calculator

extern "C" polyglue_status verify_foreign_calculator(polyglue_token owner) {
    try {
        return calculator::CalculatorChecks::verifyOnOtherThread(calculator::Calculator::connect(owner));
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" polyglue_status set_cpp_calculator_service(void) {
    try {
        polyglue::ServiceRegistry::set<calculator::Calculator>(std::make_shared<calculator::NativeCalculator>());
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" polyglue_status verify_calculator_service(void) {
    try {
        return calculator::CalculatorChecks::verifyOnOtherThread(polyglue::ServiceRegistry::get<calculator::Calculator>());
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}
