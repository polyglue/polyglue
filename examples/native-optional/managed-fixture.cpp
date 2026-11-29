#include "managed-fixture.h"

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "polyglue-native.hpp"

namespace {

using preferences::Preferences;
using preferences::Search;
using preferences::Selection;
using ProbeResult = polyglue::Result<std::optional<std::int32_t>, std::optional<std::string>>;

class PreferencesProvider final : public Preferences::Provider {
   public:
    std::optional<Selection> select(Search search) override {
        return search.filter;
    }

    void lookup(std::optional<std::string> query, polyglue::Completion<std::optional<std::string>> completion) override {
        const auto status = query == "fail" ? completion.fail(PG_PROVIDER_FAILED) : completion.complete(query);

        if (status != PG_OK) {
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

}

extern "C" pg_status pg_optional_fixture_bind(pg_token context, pg_token* owner) {
    std::unique_ptr<Preferences::Provider> provider = std::make_unique<PreferencesProvider>();
    return Preferences::bind(context, provider, owner);
}

extern "C" pg_status pg_optional_fixture_verify(pg_token context, pg_token owner) {
    try {
        auto service = Preferences::connect(context, owner);
        const auto absent = service->select(Search{});
        const std::vector<std::uint8_t> bytes{0, 255};
        const auto present = service->select(Search{Selection{std::string{}, false, 0, bytes}});

        if (absent || !present || present->label != "" || present->enabled != false || present->limit != 0 || present->attachment != bytes) {
            return PG_INVALID_DESCRIPTOR;
        }

        const auto missing = service->probe(std::nullopt);
        const auto rejected = service->probe(-1);

        if (!missing.isSuccess() || missing.value() || rejected.isSuccess() || rejected.error()) {
            return PG_INVALID_DESCRIPTOR;
        }

        if (service->lookup(std::nullopt).get() || service->lookup("").get() != "") {
            return PG_INVALID_DESCRIPTOR;
        }

        try {
            (void)service->lookup("fail").get();
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == PG_PROVIDER_FAILED ? PG_OK : error.status();
        }

        return PG_INVALID_DESCRIPTOR;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    }
}
