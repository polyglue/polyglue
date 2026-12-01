#include <cstdlib>
#include <memory>
#include <vector>

#include "choices-fixture.h"
#include "polyglue-native.hpp"

using nominal_lists::Access;
using nominal_lists::Choices;
using nominal_lists::Mode;
using nominal_lists::Selection;

namespace nominal_lists::check {

using Outcome = polyglue::Result<std::vector<Mode>, std::vector<Access>>;

const std::vector<Mode> expected{Mode::Pending, Mode::Active, Mode::Pending};

class CppChoices final : public Choices::Provider {
   public:
    Selection echo(Selection value) override { return value; }

    Outcome report(std::vector<Access> grants) override {
        return grants.empty() ? Outcome::success(expected) : Outcome::failure(grants);
    }

    void confirm(std::vector<Mode> modes, polyglue::Completion<std::vector<Mode>> completion) override {
        if (completion.complete(modes) != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

// The C++ client reads the C provider's nominal lists.
class ChoicesClient {
   public:
    static void verify(polyglue_token context, polyglue_token owner) {
        const auto client = Choices::connect(owner);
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
            if (error.status() != polyglue::Status::InvalidArgument) {
                std::abort();
            }
        }
    }
};

}  // namespace nominal_lists::check

using nominal_lists::check::CppChoices;
using nominal_lists::check::ChoicesClient;

int main() {
    polyglue_token context{};
    polyglue_token cOwner{};
    polyglue_token cppOwner{};
    std::unique_ptr<Choices::Provider> provider = std::make_unique<CppChoices>();

    if (polyglue_context_open(&context) != POLYGLUE_OK || bind_c_choices(context, &cOwner) != POLYGLUE_OK || Choices::bind(context, provider, &cppOwner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    ChoicesClient::verify(context, cOwner);
    check_c_choices(context, cppOwner, nullptr);
    return polyglue_provider_release(cOwner) == POLYGLUE_OK && polyglue_provider_release(cppOwner) == POLYGLUE_OK && polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
