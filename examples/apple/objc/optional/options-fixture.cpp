#include "options-fixture.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-code.hpp>
#include <polyglue/status-guard.hpp>
#include <string>
#include <vector>

#include "objc-options.hpp"

namespace objc_options::fixture {

class NativeOptions final : public objc_options::OptionsStore {
   public:
    std::optional<objc_options::Options> select(std::optional<objc_options::Options> input) override { return input; }
    std::optional<std::uint64_t> wide(std::optional<std::uint64_t> value) override { return value; }
    std::optional<float> ratio(std::optional<float> value) override { return value; }
    std::optional<objc_options::Options> missing() override { return std::nullopt; }
    std::vector<std::uint64_t> exact(std::vector<std::uint64_t> input) override { return input; }
    std::optional<std::vector<float>> samples(std::optional<std::vector<float>> input) override { return input; }
    objc_options::Settings settings(objc_options::Settings input) override { return input; }
    std::vector<std::string> texts(std::vector<std::string> input) override { return input; }
    objc_options::Batch batch(objc_options::Batch input) override { return input; }
    std::vector<std::uint64_t> boxes(std::vector<std::uint64_t> input) override { return input; }
    std::vector<bool> bits(std::vector<bool> input) override { return input; }
    objc_options::NumericLists numbers(objc_options::NumericLists input) override { return input; }

    std::optional<std::string> text(std::optional<std::string> value) override {
        if (value == "fail") {
            throw polyglue::RuntimeError(polyglue::Status::ProviderFailed);
        }

        return value;
    }
};

// The exported entry points as C++ code, so each export only converts the returned status at the C boundary.
class Exports {
   public:
    static polyglue::Status fixtureSetOptions() {
        polyglue::ServiceRegistry::set<objc_options::OptionsStore>(std::make_shared<NativeOptions>());
        return polyglue::Status::Ok;
    }

    static polyglue::Status fixtureVerifyOptions() {
        const auto client = polyglue::ServiceRegistry::get<objc_options::OptionsStore>();
        const std::vector<std::uint8_t> bytes{0, 255};
        const auto present = client->select(objc_options::Options{std::string{}, bytes, false, 0, -0.0f, objc_options::Availability::Unknown});

        if (!present || present->label != "" || present->payload != bytes || present->enabled != false || present->limit != 0 || !present->ratio || !std::signbit(*present->ratio) || present->availability != objc_options::Availability::Unknown) {
            return polyglue::Status::InvalidDescriptor;
        }

        const auto wide = std::numeric_limits<std::uint64_t>::max();
        if (client->select(std::nullopt) || client->missing() || client->wide(std::nullopt) || client->wide(wide) != wide || client->text(std::nullopt) || client->text("") != "") {
            return polyglue::Status::InvalidDescriptor;
        }

        const std::vector<std::uint64_t> exact{wide, UINT64_C(9007199254740993)};
        auto settings = objc_options::Settings{7};
        settings.samples = std::vector<float>{-0.0f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()};
        const auto received = client->settings(settings);

        if (client->exact(exact) != exact || client->samples(std::nullopt) || client->samples(std::vector<float>{}) != std::vector<float>{} ||
            received.accountId != 7 || received.switches != polyglue::BoolArray{true, false} ||
            received.maxima != std::vector<std::uint64_t>{wide} || !received.samples || received.samples->size() != 3 ||
            !std::signbit((*received.samples)[0]) || !std::isinf((*received.samples)[1]) || !std::isnan((*received.samples)[2])) {
            return polyglue::Status::InvalidDescriptor;
        }

        bool rejected = false;

        const std::vector<std::string> names{std::string{"a\0b", 3}, "", std::string{"a\0b", 3}};
        const std::vector<std::vector<std::uint8_t>> blobs{bytes, {}, bytes};
        const auto batch = client->batch(objc_options::Batch{names, blobs});

        if (client->texts(names) != names || !client->texts({}).empty() || batch.names != names || batch.blobs != blobs) {
            return polyglue::Status::InvalidDescriptor;
        }

        auto values = objc_options::NumericLists{};
        values.samples = std::vector<float>{-0.0f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()};
        const auto returned = client->numbers(values);

        if (client->boxes(exact) != exact || !client->boxes({}).empty() || client->bits({true, false, true}) != std::vector<bool>{true, false, true} ||
            returned.uint64Values != exact || returned.int64Values != std::vector<std::int64_t>{INT64_MIN, INT64_MAX} || !returned.samples ||
            returned.samples->size() != 3 || !std::signbit((*returned.samples)[0]) || !std::isinf((*returned.samples)[1]) || !std::isnan((*returned.samples)[2]) ||
            returned.measurements.size() != 2 || !std::signbit(returned.measurements[0]) || returned.measurements[1] != 1.5) {
            return polyglue::Status::InvalidDescriptor;
        }

        try {
            (void)client->boxes({42});
            return polyglue::Status::InvalidDescriptor;
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::InvalidDescriptor) {
                return error.status();
            }
        }

        try {
            (void)client->texts({"reject"});
            return polyglue::Status::InvalidDescriptor;
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::InvalidDescriptor) {
                return error.status();
            }
        }

        try {
            (void)client->exact({42});
        } catch (const polyglue::RuntimeError& error) {
            if (error.status() != polyglue::Status::InvalidDescriptor) {
                return error.status();
            }

            rejected = true;
        }

        if (!rejected) {
            return polyglue::Status::InvalidDescriptor;
        }

        try {
            (void)client->wide(42);
        } catch (const polyglue::RuntimeError& error) {
            return error.status() == polyglue::Status::InvalidDescriptor ? polyglue::Status::Ok : error.status();
        }

        return polyglue::Status::InvalidDescriptor;
    }
};

}  // namespace objc_options::fixture

using objc_options::fixture::NativeOptions;

extern "C" polyglue_status polyglue_fixture_set_options(void) {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(objc_options::fixture::Exports::fixtureSetOptions));
}

extern "C" polyglue_status polyglue_fixture_verify_options(void) {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(objc_options::fixture::Exports::fixtureVerifyOptions));
}
