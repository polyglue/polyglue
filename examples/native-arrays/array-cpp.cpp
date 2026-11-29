#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "array-fixture.h"
#include "polyglue-native.hpp"

class ArrayProvider final : public arrays::Store::Provider {
   public:
    arrays::Packet echo(arrays::Packet input) override { return input; }

    std::vector<std::uint64_t> wide(std::vector<std::uint64_t> input) override { return input; }

    polyglue::Result<std::vector<float>, polyglue::BoolArray> inspect(std::optional<std::vector<float>> input) override {
        using Outcome = polyglue::Result<std::vector<float>, polyglue::BoolArray>;
        return input ? Outcome::success(*input) : Outcome::failure({true, false});
    }

    void measure(std::string label, std::vector<double> readings, polyglue::Completion<std::vector<double>> completion) override {
        if (label != "x" || completion.complete(readings) != PG_OK) {
            std::abort();
        }
    }
};

int main() {
    pg_token context{};
    pg_token cOwner{};
    pg_token cppOwner{};
    std::unique_ptr<arrays::Store::Provider> provider = std::make_unique<ArrayProvider>();

    if (pg_context_open(&context) != PG_OK || pg_fixture_array_bind(context, &cOwner) != PG_OK || arrays::Store::bind(context, provider, &cppOwner) != PG_OK) {
        return EXIT_FAILURE;
    }

    const bool fromC = pg_fixture_array_check(context, cppOwner);
    auto client = arrays::Store::connect(context, cOwner);
    const auto response = client->echo(arrays::Packet{"x"});
    const std::vector<std::uint64_t> wide{UINT64_MAX, UINT64_C(9007199254740993)};
    const std::vector<double> readings{0.5, -8.0};
    const auto outcome = client->inspect(std::vector<float>{1.5f});
    const bool fromCpp = response.label == "x" && response.enabled == polyglue::BoolArray{true, false} && !response.samples &&
                         client->wide(wide) == wide && client->measure("x", readings).get() == readings &&
                         outcome.isSuccess() && outcome.value() == std::vector<float>{1.5f};
    client.reset();
    const bool released = pg_provider_release(cOwner) == PG_OK && pg_provider_release(cppOwner) == PG_OK;
    return fromC && fromCpp && released && pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
