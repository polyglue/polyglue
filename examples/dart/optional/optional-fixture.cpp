#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <polyglue/dart-entry.hpp>

#include "managed-fixture.h"
#include "polyglue-native.hpp"

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_bind_preferences(const pg_token* context, pg_token* owner) {
    return pg_optional_fixture_bind(*context, owner);
}

extern "C" PG_DART_EXPORT pg_status PG_CALL pg_fixture_verify_selection(polyglue::dart::Attachment* attachment, const pg_token* owner) {
    const polyglue::dart::Entry entry(attachment);

    try {
        const auto provider = preferences::OptionalSelection::connect(*owner);
        const auto absent = provider->select(std::nullopt);
        const std::vector<std::uint8_t> bytes{0, 255};
        const auto present = provider->select(preferences::Selection{std::string{}, false, 0, bytes});
        const auto rejected = provider->select(preferences::Selection{std::nullopt, std::nullopt, -1, std::nullopt});

        if (!absent.isSuccess() || absent.value() || !present.isSuccess() || !present.value() || rejected.isSuccess() || rejected.error()) {
            return PG_INVALID_DESCRIPTOR;
        }

        const auto& value = *present.value();
        return value.label == "" && value.enabled == false && value.limit == 0 && value.attachment == bytes ? PG_OK : PG_INVALID_DESCRIPTOR;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}
