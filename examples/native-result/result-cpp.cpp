#include <cstdlib>
#include <memory>
#include <string>
#include <type_traits>

#include "login-provider.hpp"
#include "polyglue-native.hpp"

using auth::LoginError;
using auth::LoginService;

namespace auth::check {

using LoginResult = polyglue::Result<auth::Session, LoginError>;
using LogoutResult = polyglue::Result<void, std::string>;

static_assert(!std::is_default_constructible_v<LoginResult>);
static_assert(!std::is_default_constructible_v<LogoutResult>);

}  // namespace auth::check

int main() {
    polyglue_token context{};
    polyglue_token owner{};

    if (polyglue_context_open(&context) != POLYGLUE_OK || auth::sample::LoginProviders::bind(context, &owner) != POLYGLUE_OK) {
        return EXIT_FAILURE;
    }

    auto client = LoginService::connect(owner);
    const auto accepted = client->login("user@example.org", "test").get();
    const auto rejected = client->login("user@example.org", "").get();
    const auto loggedOut = client->logout().get();
    const auto valid = client->validate("user@example.org");
    const auto invalid = client->validate("");

    if (!accepted.isSuccess() || accepted.value().userId != "user@example.org" || rejected.isSuccess() || rejected.error() != LoginError::InvalidCredentials) {
        return EXIT_FAILURE;
    }

    if (!loggedOut.isSuccess() || !valid.isSuccess() || valid.value() != 42 || invalid.isSuccess() || invalid.error() != 42) {
        return EXIT_FAILURE;
    }

    try {
        (void)client->login("", "test").get();
        return EXIT_FAILURE;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::ProviderFailed) {
            return EXIT_FAILURE;
        }
    }

    client.reset();
    return polyglue_provider_release(owner) == POLYGLUE_OK && polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
