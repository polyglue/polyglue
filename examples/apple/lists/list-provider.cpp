#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <scalar-lists/ListFixture.hpp>
#include <scalar-lists/Sample.hpp>
#include <scalar-lists/Store.hpp>
#include <vector>

namespace scalar_lists::fixture {

class ListStore final : public scalar_lists::Store {
   public:
    scalar_lists::Sample echo(scalar_lists::Sample input) override { return input; }

    polyglue::Result<std::vector<float>, std::vector<bool>> inspect(std::optional<std::vector<float>> input) override {
        using Result = polyglue::Result<std::vector<float>, std::vector<bool>>;
        return input ? Result::success(std::move(*input)) : Result::failure({true, false, true});
    }

    void measure(std::vector<double> input, polyglue::Completion<std::vector<double>> completion) override {
        if (completion.complete(input) != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

}  // namespace scalar_lists::fixture

using scalar_lists::fixture::ListStore;

void scalar_lists::ListFixture::setService() {
    polyglue::ServiceRegistry::set<scalar_lists::Store>(std::make_shared<ListStore>());
}

bool scalar_lists::ListFixture::verify() {
    const auto client = polyglue::ServiceRegistry::get<scalar_lists::Store>();
    const auto sample = client->echo(scalar_lists::Sample{});
    const std::vector<std::uint64_t> exact{UINT64_MAX, UINT64_C(9007199254740993)};
    const std::vector<bool> switches{true, false, true};
    const auto checked = client->inspect(std::vector<float>{-0.0f, 1.5f});
    const auto absent = client->inspect(std::nullopt);
    const std::vector<double> numbers{2.0, -3.5, 2.0};
    const auto measured = client->measure(numbers).get();
    return sample.maxima == exact && sample.switches == switches && !sample.readings && !sample.reference && checked.isSuccess() &&
           checked.value().size() == 2 && std::signbit(checked.value()[0]) && checked.value()[1] == 1.5f && !absent.isSuccess() &&
           absent.error() == switches && measured == numbers;
}
