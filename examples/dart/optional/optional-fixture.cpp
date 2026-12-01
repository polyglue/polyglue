#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <polyglue/dart-entry.hpp>

#include "managed-fixture.h"
#include "polyglue-native.hpp"

namespace preferences::fixture {

class SettingsEcho final : public preferences::ProfileSettingsStore {
   public:
    preferences::ProfileSettings echo(preferences::ProfileSettings input) override { return input; }
};

}  // namespace preferences::fixture

using preferences::fixture::SettingsEcho;

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind_preferences(const polyglue_token* context, polyglue_token* owner) {
    return polyglue_optional_fixture_bind(*context, owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_bind_settings(const polyglue_token* context, polyglue_token* owner) {
    std::unique_ptr<preferences::ProfileSettingsStore> provider = std::make_unique<SettingsEcho>();
    return preferences::ProfileSettingsStore::bind(*context, provider, owner);
}

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify_settings(polyglue::dart::Attachment* attachment, const polyglue_token* owner) {
    const polyglue::dart::Entry entry(attachment);

    try {
        const auto provider = preferences::ProfileSettingsStore::connect(*owner);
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

extern "C" POLYGLUE_DART_EXPORT polyglue_status POLYGLUE_CALL polyglue_fixture_verify_selection(polyglue::dart::Attachment* attachment, const polyglue_token* owner) {
    const polyglue::dart::Entry entry(attachment);

    try {
        const auto provider = preferences::OptionalSelection::connect(*owner);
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
