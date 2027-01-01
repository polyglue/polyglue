#include "login-provider.hpp"

#include <auth/LoginError.hpp>
#include <auth/LoginService.hpp>
#include <auth/Session.hpp>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

using auth::LoginError;
using auth::LoginService;
using auth::Session;

namespace auth::sample {

using LoginResult = polyglue::Result<Session, LoginError>;
using LogoutResult = polyglue::Result<void, std::string>;
using ValidationResult = polyglue::Result<std::int32_t, std::int32_t>;

class Login final : public LoginService {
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

void LoginProviders::setService() {
    polyglue::ServiceRegistry::set<LoginService>(std::make_shared<Login>());
}

}  // namespace auth::sample
