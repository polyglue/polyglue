#include <polyglue/dart-entry.hpp>
#include <polyglue/service-registry.hpp>

#include "login-provider.hpp"
#include "polyglue-native.hpp"

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_set_login() {
    try {
        auth::sample::LoginProviders::setService();
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify_proof(polyglue::dart::Attachment* attachment) {
    const polyglue::dart::Entry entry(attachment);

    try {
        const auto proof = polyglue::ServiceRegistry::get<auth::LoginProof>();
        const std::vector<std::uint8_t> original{255, 0, 128};
        const auto success = proof->verify(original);
        const auto failure = proof->verify({});

        if (!success.isSuccess() || success.value() != original || failure.isSuccess() || failure.error() != auth::LoginError::InvalidCredentials) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}
