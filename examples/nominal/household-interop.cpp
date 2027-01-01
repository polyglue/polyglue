#include "household-interop.h"

#include <polyglue/service.h>

#include <household/Availability.hpp>
#include <household/Configuration.hpp>
#include <household/Envelope.hpp>
#include <household/Sharing.hpp>
#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-guard.hpp>
#include <polyglue/status.hpp>

namespace household {

class NativeConfiguration final : public Configuration {
   public:
    Envelope configure(Envelope input) override { return input; }

    Availability invalidResult() override { return static_cast<Availability>(42); }

    Sharing invalidFlags() override { return Sharing::Read; }

    Availability select(Availability availability, Sharing sharing) override { return sharing == Sharing::None ? Availability::Current : availability; }
};

// Checks the current configuration service through the C++ API.
class ConfigurationChecks {
   public:
    static polyglue::Status verify() {
        const auto configuration = polyglue::ServiceRegistry::get<Configuration>();
        const auto response = configuration->configure({{Availability::Default, Sharing::All}});

        if (response.settings.availability != Availability::Default || response.settings.sharing.bits() != 2147483649u || configuration->invalidResult() != Availability::Current) {
            return polyglue::Status::InternalError;
        }

        if (configuration->select(Availability::Default, Sharing::All) != Availability::Default || configuration->select(Availability::Default, Sharing::None) != Availability::Current) {
            return polyglue::Status::InternalError;
        }

        return polyglue::Status::Ok;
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
        return household::ConfigurationChecks::verify();
    }
};

}  // namespace household

extern "C" polyglue_status set_cpp_configuration_service(void) {
    return polyglue::StatusGuard::run(household::Exports::setCppConfigurationService);
}

extern "C" polyglue_status verify_configuration_service(void) {
    return polyglue::StatusGuard::run(household::Exports::verifyConfigurationService);
}

extern "C" polyglue_status get_configuration_service(polyglue_token* owner) {
    return owner == nullptr ? polyglue::Status::InvalidArgument : polyglue_service_get(polyglue_service("household.Configuration"), owner, nullptr);
}
