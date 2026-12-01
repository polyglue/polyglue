#include <emscripten.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <vector>

#include "polyglue-native.hpp"

namespace web_preferences::fixture {

class PreferencesProvider final : public web_preferences::Preferences {
   public:
    std::optional<web_preferences::Selection> select(std::optional<web_preferences::Selection> input) override {
        return input;
    }

    std::optional<std::string> lookup(std::optional<std::string> query) override {
        if (query == "fail") {
            throw polyglue::RuntimeError(polyglue::Status::ProviderFailed);
        }

        return query;
    }

    std::optional<std::int32_t> limit(std::optional<std::int32_t> value) override {
        return value;
    }

    std::vector<std::uint64_t> wide(std::vector<std::uint64_t> input) override {
        return input;
    }

    std::vector<std::uint64_t> sequence(std::vector<std::uint64_t> input) override {
        return input;
    }

    std::vector<std::string> texts(std::vector<std::string> input) override {
        return input;
    }

    std::vector<std::vector<std::uint8_t>> binary(std::vector<std::vector<std::uint8_t>> input) override {
        return input;
    }
};

}  // namespace web_preferences::fixture

using web_preferences::fixture::PreferencesProvider;

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_set_service() {
    try {
        polyglue::ServiceRegistry::set<web_preferences::Preferences>(std::make_shared<PreferencesProvider>());
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    } catch (...) {
        return POLYGLUE_INTERNAL_ERROR;
    }
}

extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_fixture_verify_service() {
    try {
        const auto provider = polyglue::ServiceRegistry::get<web_preferences::Preferences>();
        const std::vector<std::uint8_t> bytes{0, 255};
        auto supplied = web_preferences::Selection{"", false, bytes, std::nullopt, 0};
        const std::vector<std::vector<std::uint8_t>> blobs{bytes, {}, bytes};
        supplied.blobs = blobs;
        const auto selection = provider->select(supplied);
        const std::vector<std::uint64_t> wide{UINT64_MAX, UINT64_C(9007199254740993)};

        if (provider->select(std::nullopt) || provider->lookup(std::nullopt) || provider->lookup("") != "" || provider->limit(std::nullopt) || provider->limit(0) != 0 || provider->wide(wide) != wide) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        if (provider->sequence(wide) != wide || !provider->sequence({}).empty()) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        const std::string greeting{"New user\0💡", 13};
        const std::vector<std::string> names{greeting, "", greeting};

        if (provider->texts(names) != names || provider->binary(blobs) != blobs || !provider->binary({}).empty()) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        try {
            provider->sequence({42});
            return POLYGLUE_INVALID_DESCRIPTOR;
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::InvalidDescriptor) {
                return polyglue::StatusCode::code(error.status());
            }
        }

        const bool correct = selection && selection->enabled == false && selection->label.empty() && selection->attachment == bytes &&
                             !selection->biography && selection->accountId == 0 && selection->mode == web_preferences::Mode::Ready &&
                             selection->switches == polyglue::BoolArray{true, false} && !selection->samples && selection->maxima == std::vector<std::uint64_t>{UINT64_MAX} &&
                             selection->digits == wide && selection->decisions == std::vector<bool>{true, false, true} && !selection->rates &&
                             selection->names == names && selection->blobs == blobs;
        return correct ? POLYGLUE_OK : POLYGLUE_INVALID_DESCRIPTOR;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}
