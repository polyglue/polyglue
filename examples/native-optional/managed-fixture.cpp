#include "managed-fixture.h"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-guard.hpp>
#include <polyglue/status.hpp>
#include <preferences/Preferences.hpp>
#include <preferences/Search.hpp>
#include <preferences/Selection.hpp>
#include <string>
#include <vector>

using preferences::Preferences;
using preferences::Search;
using preferences::Selection;

namespace preferences::fixture {

using ProbeResult = polyglue::Result<std::optional<std::int32_t>, std::optional<std::string>>;

class PreferencesProvider final : public Preferences {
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

namespace preferences::fixture {

class PreferencesChecks {
   public:
    static polyglue::Status verify(const std::shared_ptr<Preferences>& service) {
        const auto absent = service->select(Search{});
        const std::vector<std::uint8_t> bytes{0, 255};
        const auto present = service->select(Search{Selection{std::string{}, false, 0, bytes}});

        if (absent || !present || present->label != "" || present->enabled != false || present->limit != 0 || present->attachment != bytes) {
            return polyglue::Status::InvalidDescriptor;
        }

        const auto missing = service->probe(std::nullopt);
        const auto rejected = service->probe(-1);

        if (!missing.isSuccess() || missing.value() || rejected.isSuccess() || rejected.error()) {
            return polyglue::Status::InvalidDescriptor;
        }

        if (service->lookup(std::nullopt).get() || service->lookup("").get() != "") {
            return polyglue::Status::InvalidDescriptor;
        }

        try {
            (void)service->lookup("fail").get();
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::ProviderFailed ? polyglue::Status::Ok : error.status();
        }

        return polyglue::Status::InvalidDescriptor;
    }
};

// The exported entry points as C++ code, so each export only converts the returned status at the C boundary.
class Exports {
   public:
    static polyglue::Status optionalFixtureSetService() {
        polyglue::ServiceRegistry::set<Preferences>(std::make_shared<PreferencesProvider>());
        return polyglue::Status::Ok;
    }

    static polyglue::Status optionalFixtureVerifyService() {
        return preferences::fixture::PreferencesChecks::verify(polyglue::ServiceRegistry::get<Preferences>());
    }
};

}  // namespace preferences::fixture

extern "C" polyglue_status polyglue_optional_fixture_set_service(void) {
    return polyglue::StatusGuard::run(preferences::fixture::Exports::optionalFixtureSetService);
}

extern "C" polyglue_status polyglue_optional_fixture_verify_service(void) {
    return polyglue::StatusGuard::run(preferences::fixture::Exports::optionalFixtureVerifyService);
}
