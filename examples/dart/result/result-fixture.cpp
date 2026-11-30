#include <polyglue/dart-entry.hpp>

#include "polyglue-native.hpp"

polyglue_status bind_login_provider(polyglue_token context, polyglue_token* owner);

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind_login(const polyglue_token* context, polyglue_token* owner) {
    return bind_login_provider(*context, owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify_proof(polyglue::dart::Attachment* attachment, const polyglue_token* owner) {
    const polyglue::dart::Entry entry(attachment);

    try {
        const auto proof = auth::LoginProof::connect(*owner);
        const std::vector<std::uint8_t> original{255, 0, 128};
        const auto success = proof->verify(original);
        const auto failure = proof->verify({});

        if (!success.isSuccess() || success.value() != original || failure.isSuccess() || failure.error() != auth::LoginError::InvalidCredentials) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}
