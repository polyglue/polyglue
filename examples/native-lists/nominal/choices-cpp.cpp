#include <cstdlib>
#include <memory>
#include <vector>

#include "choices-fixture.h"
#include "nominal-lists.hpp"

#include <polyglue/service-registry.hpp>

using nominal_lists::Sharing;
using nominal_lists::Choices;
using nominal_lists::Availability;
using nominal_lists::Selection;

namespace nominal_lists::check {

using Outcome = polyglue::Result<std::vector<Availability>, std::vector<Sharing>>;

const std::vector<Availability> expected{Availability::Pending, Availability::Active, Availability::Pending};

class CppChoices final : public Choices::Provider {
   public:
    Selection echo(Selection value) override { return value; }

    Outcome report(std::vector<Sharing> grants) override {
        return grants.empty() ? Outcome::success(expected) : Outcome::failure(grants);
    }

    void confirm(std::vector<Availability> availabilities, polyglue::Completion<std::vector<Availability>> completion) override {
        if (completion.complete(availabilities) != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

// The C++ client reads the C provider's nominal lists.
class ChoicesClient {
   public:
    static void verify() {
        const auto client = polyglue::ServiceRegistry::get<Choices>();
        const std::vector<Sharing> bits{Sharing::Remote | Sharing::Write, Sharing{}};
        const auto defaults = client->echo(Selection{});
        const auto echo = client->echo(Selection{expected, bits});
        const auto success = client->report({});
        const auto failure = client->report(bits);
        auto pending = client->confirm(expected);
        finish_c_choices();

        if (defaults.availabilities != expected || defaults.grants || echo.availabilities != expected || echo.grants != bits ||
            !success.isSuccess() || success.value() != expected || failure.isSuccess() || failure.error() != bits || pending.get() != expected) {
            std::abort();
        }

        try {
            (void)client->echo(Selection{{static_cast<Availability>(0)}});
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

// The C fixture takes C tickets, so the check passes it the runtime context and the service ticket of each implementation.
int main() {
    const auto key = nominal_lists_choices_service_key();
    polyglue_token context{};
    polyglue_token cOwner{};
    polyglue_token cppOwner{};

    if (polyglue_runtime_context(&context) != POLYGLUE_OK || bind_c_choices(context, &cOwner) != POLYGLUE_OK || polyglue_service_set(key, cOwner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    ChoicesClient::verify();
    polyglue::ServiceRegistry::set<Choices>(std::make_shared<CppChoices>());

    if (polyglue_service_get(key, &cppOwner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    check_c_choices(context, cppOwner, nullptr);
    polyglue::ServiceRegistry::clear<Choices>();
    return polyglue_provider_release(cOwner) == POLYGLUE_OK && polyglue_provider_release(cppOwner) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
