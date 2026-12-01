#include <app/calculator/calculator.hpp>
#include <polyglue/service-registry.hpp>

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
    polyglue::ServiceRegistry::set<calculator::Calculator>(std::make_shared<Adder>());
    const auto answer = polyglue::ServiceRegistry::get<calculator::Calculator>()->sum({20, 22});
    const auto passed = answer.value == 42 && answer.nonnegativeRight;
    polyglue::ServiceRegistry::clear<calculator::Calculator>();
    std::puts(passed ? "Umbrella header passed" : "Umbrella header failed");
    return passed ? EXIT_SUCCESS : EXIT_FAILURE;
}
