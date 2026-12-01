#include "managed-fixture.h"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <vector>

#include "polyglue-native.hpp"

using preferences::Preferences;
using preferences::Search;
using preferences::Selection;

namespace preferences::fixture {

using ProbeResult = polyglue::Result<std::optional<std::int32_t>, std::optional<std::string>>;

class PreferencesProvider final : public Preferences::Provider {
   public:
    std::optional<Selection> select(Search search) override {
        return search.filter;
    }

    void lookup(std::optional<std::string> query, polyglue::Completion<std::optional<std::string>> completion) override {
        const auto status = query == "fail" ? completion.fail(polyglue::Status::ProviderFailed) : completion.complete(query);

        if (status != polyglue::Status::Ok) {
            std::abort();
        }
    }

    ProbeResult probe(std::optional<std::int32_t> limit) override {
        if (limit == -1) {
            return ProbeResult::failure(std::nullopt);
        }

        return ProbeResult::success(limit);
    }
};

}  // namespace preferences::fixture

using preferences::fixture::PreferencesProvider;

extern "C" polyglue_status polyglue_optional_fixture_bind(polyglue_token context, polyglue_token* owner) {
    std::unique_ptr<Preferences::Provider> provider = std::make_unique<PreferencesProvider>();
    return Preferences::bind(context, provider, owner);
}

namespace preferences::fixture {

class PreferencesChecks {
   public:
    static polyglue_status verify(const std::shared_ptr<Preferences>& service) {
        const auto absent = service->select(Search{});
        const std::vector<std::uint8_t> bytes{0, 255};
        const auto present = service->select(Search{Selection{std::string{}, false, 0, bytes}});

        if (absent || !present || present->label != "" || present->enabled != false || present->limit != 0 || present->attachment != bytes) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        const auto missing = service->probe(std::nullopt);
        const auto rejected = service->probe(-1);

        if (!missing.isSuccess() || missing.value() || rejected.isSuccess() || rejected.error()) {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        if (service->lookup(std::nullopt).get() || service->lookup("").get() != "") {
            return POLYGLUE_INVALID_DESCRIPTOR;
        }

        try {
            (void)service->lookup("fail").get();
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::ProviderFailed ? POLYGLUE_OK : polyglue::StatusCode::code(error.status());
        }

        return POLYGLUE_INVALID_DESCRIPTOR;
    }
};

}  // namespace preferences::fixture

extern "C" polyglue_status polyglue_optional_fixture_verify(polyglue_token owner) {
    try {
        return preferences::fixture::PreferencesChecks::verify(Preferences::connect(owner));
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

extern "C" polyglue_status polyglue_optional_fixture_set_service(void) {
    try {
        polyglue::ServiceRegistry::set<Preferences>(std::make_shared<PreferencesProvider>());
        return POLYGLUE_OK;
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}

extern "C" polyglue_status polyglue_optional_fixture_verify_service(void) {
    try {
        return preferences::fixture::PreferencesChecks::verify(polyglue::ServiceRegistry::get<Preferences>());
    } catch (const polyglue::RuntimeError& error) {
        return polyglue::StatusCode::code(error.status());
    }
}
