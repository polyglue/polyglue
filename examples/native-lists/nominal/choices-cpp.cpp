#include <cstdlib>
#include <memory>
#include <nominal-lists/Availability.hpp>
#include <nominal-lists/Choices.hpp>
#include <nominal-lists/Selection.hpp>
#include <nominal-lists/Sharing.hpp>
#include <polyglue/service-registry.hpp>
#include <vector>

#include "choices-fixture.h"
#include "choices-handover.h"

using nominal_lists::Availability;
using nominal_lists::Choices;
using nominal_lists::Selection;
using nominal_lists::Sharing;

namespace nominal_lists::check {

using Outcome = polyglue::Result<std::vector<Availability>, std::vector<Sharing>>;

const std::vector<Availability> expected{Availability::Pending, Availability::Active, Availability::Pending};

class CppChoices final : public Choices {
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

using nominal_lists::check::ChoicesClient;
using nominal_lists::check::CppChoices;

// C sets its choices first and C++ calls them, then C++ sets its own and C calls them.
int main() {
    if (set_c_choices_service() != 0) {
        return EXIT_FAILURE;
    }

    ChoicesClient::verify();
    polyglue::ServiceRegistry::set<Choices>(std::make_shared<CppChoices>());
    const auto checked = check_c_choices_caller();
    polyglue::ServiceRegistry::clear<Choices>();
    return checked == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
