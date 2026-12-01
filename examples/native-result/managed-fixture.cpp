#include "managed-fixture.h"

#include "login-provider.hpp"
#include "polyglue-native.hpp"

extern "C" polyglue_status polyglue_result_fixture_bind(polyglue_token context, polyglue_token* owner) {
    return auth::sample::LoginProviders::bind(context, owner);
}

extern "C" polyglue_status polyglue_result_fixture_verify(polyglue_token owner) {
    try {
        const auto client = auth::LoginService::connect(owner);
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
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}
