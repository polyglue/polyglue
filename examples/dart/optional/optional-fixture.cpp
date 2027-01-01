#include <cstdint>
#include <memory>
#include <optional>
#include <polyglue/dart/entry.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-guard.hpp>
#include <polyglue/status.hpp>
#include <preferences/OptionalSelection.hpp>
#include <preferences/ProfileSettings.hpp>
#include <preferences/ProfileSettingsStore.hpp>
#include <preferences/Selection.hpp>
#include <string>
#include <vector>

#include "managed-fixture.h"

namespace preferences::fixture {

class SettingsEcho final : public preferences::ProfileSettingsStore {
   public:
    preferences::ProfileSettings echo(preferences::ProfileSettings input) override { return input; }
};

// The exported entry points as C++ code, so each export only converts the returned status at the C boundary.
class Exports {
   public:
    static polyglue::Status fixtureVerifySettings(polyglue::dart::Attachment* attachment) {
        const polyglue::dart::Entry entry(attachment);
        const auto provider = polyglue::ServiceRegistry::get<preferences::ProfileSettingsStore>();
        preferences::ProfileSettings input;
        input.accountId = 7;
        input.biography = std::nullopt;
        input.revision = std::nullopt;
        input.maximum = 0;
        const auto echoed = provider->echo(input);
        return !echoed.biography && !echoed.revision && echoed.maximum == 0 && echoed.accountId == 7 ? polyglue::Status::Ok : polyglue::Status::InvalidDescriptor;
    }

    static polyglue::Status fixtureVerifySelection(polyglue::dart::Attachment* attachment) {
        const polyglue::dart::Entry entry(attachment);
        const auto provider = polyglue::ServiceRegistry::get<preferences::OptionalSelection>();
        const auto absent = provider->select(std::nullopt);
        const std::vector<std::uint8_t> bytes{0, 255};
        const auto present = provider->select(preferences::Selection{std::string{}, false, 0, bytes});
        const auto rejected = provider->select(preferences::Selection{std::nullopt, std::nullopt, -1, std::nullopt});

        if (!absent.isSuccess() || absent.value() || !present.isSuccess() || !present.value() || rejected.isSuccess() || rejected.error()) {
            return polyglue::Status::InvalidDescriptor;
        }

        const auto& value = *present.value();
        return value.label == "" && value.enabled == false && value.limit == 0 && value.attachment == bytes ? polyglue::Status::Ok : polyglue::Status::InvalidDescriptor;
    }

    static polyglue::Status fixtureSetSettings() {
        polyglue::ServiceRegistry::set<preferences::ProfileSettingsStore>(std::make_shared<SettingsEcho>());
        return polyglue::Status::Ok;
    }
};

}  // namespace preferences::fixture

using preferences::fixture::SettingsEcho;

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_fixture_set_preferences() {
    return polyglue_optional_fixture_set_service();
}

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_fixture_set_settings() {
    return polyglue::StatusGuard::run(preferences::fixture::Exports::fixtureSetSettings);
}

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_fixture_verify_settings(polyglue::dart::Attachment* attachment) {
    // clang-format off
    return polyglue::StatusGuard::run([&] { return preferences::fixture::Exports::fixtureVerifySettings(attachment); });
    // clang-format on
}

extern "C" POLYGLUE_WIRE_API polyglue_status POLYGLUE_CALL polyglue_fixture_verify_selection(polyglue::dart::Attachment* attachment) {
    // clang-format off
    return polyglue::StatusGuard::run([&] { return preferences::fixture::Exports::fixtureVerifySelection(attachment); });
    // clang-format on
}
