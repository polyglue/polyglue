#ifndef ACCOUNTS_FIXTURE_AUTH_HPP
#define ACCOUNTS_FIXTURE_AUTH_HPP

#include <domain/User.hpp>
#include <domain/UserStatus.hpp>
#include <polyglue/async.hpp>
#include <polyglue/result.hpp>
#include <repository/auth.hpp>
#include <repository/login_error.hpp>
#include <string>

namespace accounts::sample {

// Signs in one fictional account and refuses every other pair with a typed error. It never writes a password anywhere.
class FixtureAuth final : public accounts::repository::Auth {
   public:
    void login(std::string username, std::string password, polyglue::Completion<polyglue::Result<accounts::domain::User, accounts::repository::LoginError>> completion) override {
        using Outcome = polyglue::Result<accounts::domain::User, accounts::repository::LoginError>;

        if (username != "ana" || password != "correct-horse") {
            (void)completion.complete(Outcome::failure(accounts::repository::LoginError::InvalidCredentials));
            return;
        }

        const accounts::domain::User user{1, "Ana", "ana@example.com", true, accounts::domain::UserStatus::Active};
        (void)completion.complete(Outcome::success(user));
    }
};

}  // namespace accounts::sample

#endif
