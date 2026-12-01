#include <polyglue/dart-entry.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-code.hpp>
#include <polyglue/status-guard.hpp>

#include "login-provider.hpp"
#include "polyglue-native.hpp"

namespace fixture {

// The exported entry points as C++ code, so each export only converts the returned status at the C boundary.
class Exports {
   public:
    static polyglue::Status fixtureVerifyProof(polyglue::dart::Attachment* attachment) {
        const polyglue::dart::Entry entry(attachment);
        const auto proof = polyglue::ServiceRegistry::get<auth::LoginProof>();
        const std::vector<std::uint8_t> original{255, 0, 128};
        const auto success = proof->verify(original);
        const auto failure = proof->verify({});

        if (!success.isSuccess() || success.value() != original || failure.isSuccess() || failure.error() != auth::LoginError::InvalidCredentials) {
            return polyglue::Status::InvalidDescriptor;
        }

        return polyglue::Status::Ok;
    }

    static polyglue::Status fixtureSetLogin() {
        auth::sample::LoginProviders::setService();
        return polyglue::Status::Ok;
    }
};

}  // namespace fixture

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_set_login() {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(fixture::Exports::fixtureSetLogin));
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify_proof(polyglue::dart::Attachment* attachment) {
    // clang-format off
    return polyglue::StatusCode::code(polyglue::StatusGuard::run([&] { return fixture::Exports::fixtureVerifyProof(attachment); }));
    // clang-format on
}
