#include <cstdint>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <vector>
#include <web-preferences/Availability.hpp>
#include <web-preferences/Preferences.hpp>
#include <web-preferences/PreferencesFixture.hpp>
#include <web-preferences/Selection.hpp>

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

// The exported entry points as C++ code, so each export only converts the returned status at the C boundary.
class Checks {
   public:
    static polyglue::Status verifyService() {
        const auto provider = polyglue::ServiceRegistry::get<web_preferences::Preferences>();
        const std::vector<std::uint8_t> bytes{0, 255};
        const std::vector<std::vector<std::uint8_t>> blobs{bytes, {}, bytes};
        web_preferences::Selection supplied;
        supplied.attachment = bytes;
        supplied.biography = std::nullopt;
        supplied.accountId = 0;
        supplied.blobs = blobs;
        const auto selection = provider->select(supplied);
        const std::vector<std::uint64_t> wide{UINT64_MAX, UINT64_C(9007199254740993)};

        if (provider->select(std::nullopt) || provider->lookup(std::nullopt) || provider->lookup("") != "" || provider->limit(std::nullopt) || provider->limit(0) != 0 || provider->wide(wide) != wide) {
            return polyglue::Status::InvalidDescriptor;
        }

        if (provider->sequence(wide) != wide || !provider->sequence({}).empty()) {
            return polyglue::Status::InvalidDescriptor;
        }

        const std::string greeting{"New user\0💡", 13};
        const std::vector<std::string> names{greeting, "", greeting};

        if (provider->texts(names) != names || provider->binary(blobs) != blobs || !provider->binary({}).empty()) {
            return polyglue::Status::InvalidDescriptor;
        }

        try {
            provider->sequence({42});
            return polyglue::Status::InvalidDescriptor;
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::ProviderFailed) {
                return error.status();
            }
        }

        const bool correct = selection && selection->enabled == false && selection->label.empty() && selection->attachment == bytes &&
                             !selection->biography && selection->accountId == 0 && selection->availability == web_preferences::Availability::Ready &&
                             selection->switches == std::vector<bool>{true, false} && !selection->samples && selection->maxima == std::vector<std::uint64_t>{UINT64_MAX} &&
                             selection->digits == wide && selection->decisions == std::vector<bool>{true, false, true} && !selection->rates &&
                             selection->names == names && selection->blobs == blobs;
        return correct ? polyglue::Status::Ok : polyglue::Status::InvalidDescriptor;
    }
};

}  // namespace web_preferences::fixture

void web_preferences::PreferencesFixture::setService() {
    polyglue::ServiceRegistry::set<web_preferences::Preferences>(std::make_shared<web_preferences::fixture::PreferencesProvider>());
}

void web_preferences::PreferencesFixture::verify() {
    const auto status = web_preferences::fixture::Checks::verifyService();

    if (status != polyglue::Status::Ok) {
        throw polyglue::RuntimeError(status);
    }
}
