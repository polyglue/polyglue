#include "managed-fixture.h"

#include <memory>
#include <polyglue/service-registry.hpp>

#include "login-provider.hpp"
#include "polyglue-native.hpp"

extern "C" polyglue_status polyglue_result_fixture_bind(polyglue_token context, polyglue_token* owner) {
    return auth::sample::LoginProviders::bind(context, owner);
}

namespace auth::sample {

class LoginChecks {
   public:
    static polyglue_status verify(const std::shared_ptr<auth::LoginService>& client) {
        const auto accepted = client->login("user@example.org", "test").get();
        const auto rejected = client->login("user@example.org", "").get();
        const auto incomplete = client->logout().get();
        const auto valid = client->validate("user@example.org");
        const auto invalid = client->validate("");

        if (!accepted.isSuccess() || accepted.value().userId != "user@example.org" || rejected.isSuccess() || rejected.error() != auth::LoginError::InvalidCredentials) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        if (incomplete.isSuccess() || incomplete.error() != "offline 🌐" || !valid.isSuccess() || valid.value() != 42 || invalid.isSuccess() || invalid.error() != 42) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        return POLYGLUE_OK;
    }
};

}  // namespace auth::sample

extern "C" polyglue_status polyglue_result_fixture_verify(polyglue_token owner) {
    try {
        return auth::sample::LoginChecks::verify(auth::LoginService::connect(owner));
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

extern "C" polyglue_status polyglue_result_fixture_set_service(void) {
    try {
        auth::sample::LoginProviders::setService();
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

extern "C" polyglue_status polyglue_result_fixture_verify_service(void) {
    try {
        return auth::sample::LoginChecks::verify(polyglue::ServiceRegistry::get<auth::LoginService>());
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}
