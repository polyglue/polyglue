#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "options-fixture.h"
#include "polyglue-native.hpp"

namespace {

class NativeOptions final : public objc_options::OptionsStore {
   public:
    std::optional<objc_options::Options> select(std::optional<objc_options::Options> input) override { return input; }
    std::optional<std::uint64_t> wide(std::optional<std::uint64_t> value) override { return value; }
    std::optional<float> ratio(std::optional<float> value) override { return value; }
    std::optional<objc_options::Options> missing() override { return std::nullopt; }

    std::optional<std::string> text(std::optional<std::string> value) override {
        if (value == "fail") {
            throw polyglue::RuntimeError(PG_PROVIDER_FAILED);
        }

        return value;
    }
};

}

extern "C" pg_status pg_fixture_bind_options(pg_token context, pg_token *owner) {
    std::unique_ptr<objc_options::OptionsStore> provider = std::make_unique<NativeOptions>();
    return objc_options::OptionsStore::bind(context, provider, owner);
}

extern "C" pg_status pg_fixture_verify_options(pg_token owner) {
    try {
        const auto client = objc_options::OptionsStore::connect(owner);
        const std::vector<std::uint8_t> bytes{0, 255};
        const auto present = client->select(objc_options::Options{std::string{}, bytes, false, 0, -0.0f, objc_options::Mode::Unknown});

        if (!present || present->label != "" || present->payload != bytes || present->enabled != false || present->limit != 0 || !present->ratio || !std::signbit(*present->ratio) || present->mode != objc_options::Mode::Unknown) {
            return PG_INVALID_DESCRIPTOR;
        }

        const auto wide = std::numeric_limits<std::uint64_t>::max();
        if (client->select(std::nullopt) || client->missing() || client->wide(std::nullopt) || client->wide(wide) != wide || client->text(std::nullopt) || client->text("") != "") {
            return PG_INVALID_DESCRIPTOR;
        }

        try {
            (void)client->wide(42);
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == PG_INVALID_DESCRIPTOR ? PG_OK : error.status();
        }

        return PG_INVALID_DESCRIPTOR;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}
