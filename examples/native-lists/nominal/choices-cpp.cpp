#include <cstdlib>
#include <memory>
#include <vector>

#include "choices-fixture.h"
#include "polyglue-native.hpp"

using nominal_lists::Access;
using nominal_lists::Choices;
using nominal_lists::Mode;
using nominal_lists::Selection;

namespace {

using Outcome = polyglue::Result<std::vector<Mode>, std::vector<Access>>;

const std::vector<Mode> expected{Mode::Pending, Mode::Active, Mode::Pending};

class CppChoices final : public Choices::Provider {
   public:
    Selection echo(Selection value) override { return value; }

    Outcome report(std::vector<Access> grants) override {
        return grants.empty() ? Outcome::success(expected) : Outcome::failure(grants);
    }

    void confirm(std::vector<Mode> modes, polyglue::Completion<std::vector<Mode>> completion) override {
        if (completion.complete(modes) != POLYGLUE_OK) {
            std::abort();
        }
    }
};

void check_cpp_choices(polyglue_token context, polyglue_token owner) {
    const auto client = Choices::connect(context, owner);
    const std::vector<Access> bits{Access::Remote | Access::Write, Access{}};
    const auto defaults = client->echo(Selection{});
    const auto echo = client->echo(Selection{expected, bits});
    const auto success = client->report({});
    const auto failure = client->report(bits);
    auto pending = client->confirm(expected);
    finish_c_choices();

    if (defaults.modes != expected || defaults.grants || echo.modes != expected || echo.grants != bits ||
        !success.isSuccess() || success.value() != expected || failure.isSuccess() || failure.error() != bits || pending.get() != expected) {
        std::abort();
    }

    try {
        (void)client->echo(Selection{{static_cast<Mode>(0)}});
        std::abort();
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != POLYGLUE_INVALID_ARGUMENT) {
            std::abort();
        }
    }
}

}  // namespace

int main() {
    polyglue_token context{};
    polyglue_token c_owner{};
    polyglue_token cpp_owner{};
    std::unique_ptr<Choices::Provider> provider = std::make_unique<CppChoices>();

    if (polyglue_context_open(&context) != POLYGLUE_OK || bind_c_choices(context, &c_owner) != POLYGLUE_OK || Choices::bind(context, provider, &cpp_owner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    check_cpp_choices(context, c_owner);
    check_c_choices(context, cpp_owner, nullptr);
    return polyglue_provider_release(c_owner) == POLYGLUE_OK && polyglue_provider_release(cpp_owner) == POLYGLUE_OK && polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
