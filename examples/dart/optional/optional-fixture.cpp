#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <polyglue/dart-entry.hpp>
#include <polyglue/service-registry.hpp>

#include "managed-fixture.h"
#include "polyglue-native.hpp"

namespace preferences::fixture {

class SettingsEcho final : public preferences::ProfileSettingsStore {
   public:
    preferences::ProfileSettings echo(preferences::ProfileSettings input) override { return input; }
};

}  // namespace preferences::fixture

using preferences::fixture::SettingsEcho;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_set_preferences() {
    return polyglue_optional_fixture_set_service();
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_set_settings() {
    try {
        polyglue::ServiceRegistry::set<preferences::ProfileSettingsStore>(std::make_shared<SettingsEcho>());
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify_settings(polyglue::dart::Attachment* attachment) {
    const polyglue::dart::Entry entry(attachment);

    try {
        const auto provider = polyglue::ServiceRegistry::get<preferences::ProfileSettingsStore>();
        auto input = preferences::ProfileSettings{7};
        input.biography = std::nullopt;
        input.revision = std::nullopt;
        input.maximum = 0;
        const auto echoed = provider->echo(input);
        return !echoed.biography && !echoed.revision && echoed.maximum == 0 && echoed.accountId == 7 ? POLYGLUE_OK : POLYGLUE_INVALID_DESCRIPTOR;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify_selection(polyglue::dart::Attachment* attachment) {
    const polyglue::dart::Entry entry(attachment);

    try {
        const auto provider = polyglue::ServiceRegistry::get<preferences::OptionalSelection>();
        const auto absent = provider->select(std::nullopt);
        const std::vector<std::uint8_t> bytes{0, 255};
        const auto present = provider->select(preferences::Selection{std::string{}, false, 0, bytes});
        const auto rejected = provider->select(preferences::Selection{std::nullopt, std::nullopt, -1, std::nullopt});

        if (!absent.isSuccess() || absent.value() || !present.isSuccess() || !present.value() || rejected.isSuccess() || rejected.error()) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        const auto& value = *present.value();
        return value.label == "" && value.enabled == false && value.limit == 0 && value.attachment == bytes ? POLYGLUE_OK : POLYGLUE_INVALID_DESCRIPTOR;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}
