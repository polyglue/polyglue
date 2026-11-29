#include "managed-fixture.h"

#include "polyglue-native.hpp"

pg_status bind_login_provider(pg_token context, pg_token* owner);

pg_status pg_result_fixture_bind(pg_token context, pg_token* owner) {
    return bind_login_provider(context, owner);
}

pg_status pg_result_fixture_verify(pg_token context, pg_token owner) {
    try {
        const auto client = auth::LoginService::connect(context, owner);
        const auto accepted = client->login("user@example.org", "test").get();
        const auto rejected = client->login("user@example.org", "").get();
        const auto incomplete = client->logout().get();
        const auto valid = client->validate("user@example.org");
        const auto invalid = client->validate("");

        if (!accepted.isSuccess() || accepted.value().userId != "user@example.org" || rejected.isSuccess() || rejected.error() != auth::LoginError::InvalidCredentials) {
            return PG_INVALID_DESCRIPTOR;
        }

        if (incomplete.isSuccess() || incomplete.error() != "offline 🌐" || !valid.isSuccess() || valid.value() != 42 || invalid.isSuccess() || invalid.error() != 42) {
            return PG_INVALID_DESCRIPTOR;
        }

        return PG_OK;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    }
}
