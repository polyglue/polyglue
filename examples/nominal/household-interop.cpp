#include "household-interop.h"

#include <polyglue/service.h>

#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-code.hpp>
#include <polyglue/status-guard.hpp>

#include "household.hpp"

namespace household {

class NativeConfiguration final : public Configuration {
   public:
    Envelope configure(Envelope input) override { return input; }

    Availability invalidResult() override { return static_cast<Availability>(42); }

    Sharing invalidFlags() override { return Sharing::Read; }

    Availability select(Availability availability, Sharing sharing) override { return sharing == Sharing::None ? Availability::Current : availability; }
};

// Checks the current configuration service through the C++ API and through the C ABI.
class ConfigurationChecks {
   public:
    static polyglue_status verify() {
        const auto configuration = polyglue::ServiceRegistry::get<Configuration>();
        const auto response = configuration->configure({{Availability::Default, Sharing::All}});

        if (response.settings.availability != Availability::Default || response.settings.sharing.bits() != 2147483649u || configuration->invalidResult() != Availability::Current) {
            return POLYGLUE_INTERNAL_ERROR;
        }

        if (configuration->select(Availability::Default, Sharing::All) != Availability::Default || configuration->select(Availability::Default, Sharing::None) != Availability::Current) {
            return POLYGLUE_INTERNAL_ERROR;
        }

        polyglue_token owner{};
        const auto found = polyglue_service_get(household_configuration_service_key(), &owner);

        if (found != POLYGLUE_OK) {
            return found;
        }

        household_envelope output{};
        household_envelope input{{42, HOUSEHOLD_SHARING_NONE}};
        const auto rejected = household_configuration_configure(owner, input, &output, nullptr);
        const auto released = polyglue_provider_release(owner);

        if (rejected != POLYGLUE_INVALID_ARGUMENT) {
            return POLYGLUE_INTERNAL_ERROR;
        }

        return released;
    }
};

// The exported entry points as C++ code, so each export only converts the returned status at the C boundary.
class Exports {
   public:
    static polyglue::Status setCppConfigurationService() {
        polyglue::ServiceRegistry::set<household::Configuration>(std::make_shared<household::NativeConfiguration>());
        return polyglue::Status::Ok;
    }

    static polyglue::Status verifyConfigurationService() {
        return polyglue::StatusCode::from(household::ConfigurationChecks::verify());
    }
};

}  // namespace household

extern "C" polyglue_status set_cpp_configuration_service(void) {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(household::Exports::setCppConfigurationService));
}

extern "C" polyglue_status verify_configuration_service(void) {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(household::Exports::verifyConfigurationService));
}

extern "C" polyglue_status get_configuration_service(polyglue_token* owner) {
    return owner == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_service_get(household_configuration_service_key(), owner);
}
