#include "calculator-interop.h"

#include <cstdint>
#include <memory>
#include <polyglue/runtime-error.hpp>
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

        return {static_cast<std::int64_t>(input.leftValue) + input.rightValue, input.rightValue >= 0};
    }

    void reset() override {}
};

}  // namespace calculator

extern "C" pg_status bind_cpp_calculator(pg_token context, pg_token* owner) {
    try {
        std::unique_ptr<calculator::Calculator> provider = std::make_unique<calculator::NativeCalculator>();
        return calculator::Calculator::bind(context, provider, owner);
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}

namespace {

pg_status verify_calculator(pg_token owner) {
    try {
        const auto calculator = calculator::Calculator::connect(owner);
        const auto response = calculator->sum({INT32_MAX, 23});

        if (response.value != INT64_C(2147483670) || !response.nonnegativeRight || calculator->sum({10, -1}).nonnegativeRight) {
            return PG_INTERNAL_ERROR;
        }

        calculator->reset();

        try {
            (void)calculator->sum({-1, 0});
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == PG_PROVIDER_FAILED ? PG_OK : PG_INTERNAL_ERROR;
        }

        return PG_INTERNAL_ERROR;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}

}  // namespace

extern "C" pg_status verify_foreign_calculator(pg_token owner) {
    try {
        pg_status result = PG_INTERNAL_ERROR;
        // clang-format off
        std::thread caller([&] {
            result = verify_calculator(owner);
        });
        // clang-format on
        caller.join();
        return result;
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}
