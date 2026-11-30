#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

#include "polyglue-native.hpp"

namespace {

using auth::LoginError;
using auth::LoginService;
using auth::Session;
using LoginResult = polyglue::Result<Session, LoginError>;
using LogoutResult = polyglue::Result<void, std::string>;
using ValidationResult = polyglue::Result<std::int32_t, std::int32_t>;

class Login final : public LoginService::Provider {
   public:
    void login(std::string email, std::string password, polyglue::Completion<LoginResult> completion) override {
        if (email.empty()) {
            check(completion.fail(POLYGLUE_PROVIDER_FAILED));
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
    static void check(polyglue_status status) {
        if (status != POLYGLUE_OK) {
            std::abort();
        }
    }
};

}  // namespace

polyglue_status bindLoginProvider(polyglue_token context, polyglue_token* owner) {
    std::unique_ptr<auth::LoginService::Provider> provider = std::make_unique<Login>();
    return auth::LoginService::bind(context, provider, owner);
}
