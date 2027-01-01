#include <auth/LoginError.hpp>
#include <auth/LoginService.hpp>
#include <auth/Session.hpp>
#include <cstdlib>
#include <polyglue/service-registry.hpp>
#include <string>
#include <type_traits>

#include "login-provider.hpp"

using auth::LoginError;
using auth::LoginService;

namespace auth::check {

using LoginResult = polyglue::Result<auth::Session, LoginError>;
using LogoutResult = polyglue::Result<void, std::string>;

static_assert(!std::is_default_constructible_v<LoginResult>);
static_assert(!std::is_default_constructible_v<LogoutResult>);

}  // namespace auth::check

int main() {
    auth::sample::LoginProviders::setService();
    auto client = polyglue::ServiceRegistry::get<LoginService>();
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
    polyglue::ServiceRegistry::clear<LoginService>();
    return EXIT_SUCCESS;
}
