#include <cstdlib>
#include <memory>
#include <string>
#include <type_traits>

#include "polyglue-native.hpp"

pg_status bind_login_provider(pg_token context, pg_token* owner);

namespace {

using auth::LoginError;
using auth::LoginService;
using LoginResult = polyglue::Result<auth::Session, LoginError>;
using LogoutResult = polyglue::Result<void, std::string>;

static_assert(!std::is_default_constructible_v<LoginResult>);
static_assert(!std::is_default_constructible_v<LogoutResult>);

}

int main() {
    pg_token context{};
    pg_token owner{};

    if (pg_context_open(&context) != PG_OK || bind_login_provider(context, &owner) != PG_OK) {
        return EXIT_FAILURE;
    }

    auto client = LoginService::connect(context, owner);
    const auto accepted = client->login("user@example.org", "test").get();
    const auto rejected = client->login("user@example.org", "").get();
    const auto logged_out = client->logout().get();
    const auto valid = client->validate("user@example.org");
    const auto invalid = client->validate("");

    if (!accepted.isSuccess() || accepted.value().userId != "user@example.org" || rejected.isSuccess() || rejected.error() != LoginError::InvalidCredentials) {
        return EXIT_FAILURE;
    }

    if (!logged_out.isSuccess() || !valid.isSuccess() || valid.value() != 42 || invalid.isSuccess() || invalid.error() != 42) {
        return EXIT_FAILURE;
    }

    try {
        (void)client->login("", "test").get();
        return EXIT_FAILURE;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != PG_PROVIDER_FAILED) {
            return EXIT_FAILURE;
        }
    }

    client.reset();
    return pg_provider_release(owner) == PG_OK && pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK ? EXIT_SUCCESS : EXIT_FAILURE;
}
