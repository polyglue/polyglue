#include "managed-fixture.h"

#include <memory>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-code.hpp>
#include <polyglue/status-guard.hpp>

#include "login-provider.hpp"
#include "polyglue-native.hpp"

namespace auth::sample {

class LoginChecks {
   public:
    static polyglue::Status verify(const std::shared_ptr<auth::LoginService>& client) {
        const auto accepted = client->login("user@example.org", "test").get();
        const auto rejected = client->login("user@example.org", "").get();
        const auto incomplete = client->logout().get();
        const auto valid = client->validate("user@example.org");
        const auto invalid = client->validate("");

        if (!accepted.isSuccess() || accepted.value().userId != "user@example.org" || rejected.isSuccess() || rejected.error() != auth::LoginError::InvalidCredentials) {
            return polyglue::Status::InvalidDescriptor;
        }

        if (incomplete.isSuccess() || incomplete.error() != "offline 🌐" || !valid.isSuccess() || valid.value() != 42 || invalid.isSuccess() || invalid.error() != 42) {
            return polyglue::Status::InvalidDescriptor;
        }

        return polyglue::Status::Ok;
    }
};

// The exported entry points as C++ code, so each export only converts the returned status at the C boundary.
class Exports {
   public:
    static polyglue::Status resultFixtureSetService() {
        auth::sample::LoginProviders::setService();
        return polyglue::Status::Ok;
    }

    static polyglue::Status resultFixtureVerifyService() {
        return auth::sample::LoginChecks::verify(polyglue::ServiceRegistry::get<auth::LoginService>());
    }
};

}  // namespace auth::sample

extern "C" polyglue_status polyglue_result_fixture_set_service(void) {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(auth::sample::Exports::resultFixtureSetService));
}

extern "C" polyglue_status polyglue_result_fixture_verify_service(void) {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(auth::sample::Exports::resultFixtureVerifyService));
}
