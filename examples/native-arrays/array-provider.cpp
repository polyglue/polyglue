#include "array-provider.h"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <vector>

#include "polyglue-native.hpp"

namespace arrays::fixture {

class ArrayProvider final : public arrays::Store::Provider {
   public:
    arrays::Packet echo(arrays::Packet input) override { return input; }

    std::vector<std::uint64_t> wide(std::vector<std::uint64_t> input) override { return input; }

    polyglue::Result<std::vector<float>, polyglue::BoolArray> inspect(std::optional<std::vector<float>> input) override {
        using Outcome = polyglue::Result<std::vector<float>, polyglue::BoolArray>;
        return input ? Outcome::success(*input) : Outcome::failure({true, false});
    }

    void measure(std::string label, std::vector<double> readings, polyglue::Completion<std::vector<double>> completion) override {
        if (label != "x" || completion.complete(readings) != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

}  // namespace arrays::fixture

using arrays::fixture::ArrayProvider;

extern "C" polyglue_status polyglue_fixture_array_bind_cpp(polyglue_token context, polyglue_token* owner) {
    try {
        std::unique_ptr<arrays::Store::Provider> provider = std::make_unique<ArrayProvider>();
        return arrays::Store::bind(context, provider, owner);
    } catch (const std::bad_alloc&) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }
}

extern "C" int polyglue_fixture_array_check_cpp(polyglue_token owner) {
    try {
        const auto client = arrays::Store::connect(owner);
        const auto response = client->echo(arrays::Packet{"x"});
        const std::vector<std::uint64_t> wide{UINT64_MAX, UINT64_C(9007199254740993)};
        const std::vector<double> readings{0.5, -8.0};
        const auto outcome = client->inspect(std::vector<float>{1.5f});
        const auto rejected = client->inspect(std::nullopt);
        return response.label == "x" && response.enabled == polyglue::BoolArray{true, false} && !response.samples &&
               client->wide(wide) == wide && client->measure("x", readings).get() == readings &&
               outcome.isSuccess() && outcome.value() == std::vector<float>{1.5f} &&
               !rejected.isSuccess() && rejected.error() == polyglue::BoolArray{true, false};
    } catch (...) {
        return 0;
    }
}
