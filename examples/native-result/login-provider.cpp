#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

#include "login-provider.hpp"

using auth::LoginError;
using auth::LoginService;
using auth::Session;

namespace auth::sample {

using LoginResult = polyglue::Result<Session, LoginError>;
using LogoutResult = polyglue::Result<void, std::string>;
using ValidationResult = polyglue::Result<std::int32_t, std::int32_t>;

class Login final : public LoginService::Provider {
   public:
    void login(std::string email, std::string password, polyglue::Completion<LoginResult> completion) override {
        if (email.empty()) {
            check(completion.fail(polyglue::Status::ProviderFailed));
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
    static void check(polyglue::Status status) {
        if (status != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

polyglue_status LoginProviders::bind(polyglue_token context, polyglue_token* owner) {
    std::unique_ptr<LoginService::Provider> provider = std::make_unique<Login>();
    return LoginService::bind(context, provider, owner);
}

void LoginProviders::setService() {
    polyglue::ServiceRegistry::set<LoginService>(std::make_shared<Login>());
}

}  // namespace auth::sample
