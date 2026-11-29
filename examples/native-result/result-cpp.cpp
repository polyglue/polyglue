#include <cstdlib>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include "polyglue-native.hpp"

namespace {

using auth::LoginError;
using auth::LoginService;
using auth::Session;
using LoginResult = polyglue::Result<Session, LoginError>;
using LogoutResult = polyglue::Result<void, std::string>;
using ValidationResult = polyglue::Result<std::int32_t, std::int32_t>;

static_assert(!std::is_default_constructible_v<LoginResult>);
static_assert(!std::is_default_constructible_v<LogoutResult>);

class Login final : public LoginService::Provider {
   public:
    void login(std::string email, std::string password, polyglue::Completion<LoginResult> completion) override {
        if (email.empty()) {
            check(completion.fail(PG_PROVIDER_FAILED));
            return;
        }

        if (password.empty()) {
            check(completion.complete(LoginResult::failure(LoginError::InvalidCredentials)));
            return;
        }

        check(completion.complete(LoginResult::success(Session{std::move(email)})));
    }

    void logout(polyglue::Completion<LogoutResult> completion) override {
        check(completion.complete(LogoutResult::success()));
    }

    ValidationResult validate(std::string email) override {
        return email.empty() ? ValidationResult::failure(42) : ValidationResult::success(42);
    }

   private:
    static void check(pg_status status) {
        if (status != PG_OK) {
            std::abort();
        }
    }
};

}

int main() {
    pg_token context{};
    pg_token owner{};
    std::unique_ptr<LoginService::Provider> provider = std::make_unique<Login>();

    if (pg_context_open(&context) != PG_OK || LoginService::bind(context, provider, &owner) != PG_OK) {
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
