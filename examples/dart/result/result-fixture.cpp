#include <polyglue/dart-entry.hpp>

#include "polyglue-native.hpp"

pg_status bind_login_provider(pg_token context, pg_token* owner);

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_bind_login(const pg_token* context, pg_token* owner) {
    return bind_login_provider(*context, owner);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_verify_proof(polyglue::dart::Attachment* attachment, const pg_token* owner) {
    const polyglue::dart::Entry entry(attachment);

    try {
        const auto proof = auth::LoginProof::connect(*owner);
        const std::vector<std::uint8_t> original{255, 0, 128};
        const auto success = proof->verify(original);
        const auto failure = proof->verify({});

        if (!success.isSuccess() || success.value() != original || failure.isSuccess() || failure.error() != auth::LoginError::InvalidCredentials) {
            return PG_INVALID_DESCRIPTOR;
        }

        return PG_OK;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}
