#include "modes-interop.h"

#include <polyglue/service.h>

#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/status-code.hpp>
#include <polyglue/status-guard.hpp>

#include "polyglue-native.hpp"

namespace modes {

class NativeConfiguration final : public Configuration {
   public:
    Envelope configure(Envelope input) override { return input; }

    Mode invalidResult() override { return static_cast<Mode>(42); }

    Access invalidFlags() override { return Access::Read; }

    Mode select(Mode mode, Access access) override { return access == Access::None ? Mode::Current : mode; }
};

// Checks the current configuration service through the C++ API and through the C ABI.
class ConfigurationChecks {
   public:
    static polyglue_status verify() {
        const auto configuration = polyglue::ServiceRegistry::get<Configuration>();
        const auto response = configuration->configure({{Mode::Default, Access::All}});

        if (response.settings.mode != Mode::Default || response.settings.access.bits() != 2147483649u || configuration->invalidResult() != Mode::Current) {
            return POLYGLUE_INTERNAL_ERROR;
        }

        if (configuration->select(Mode::Default, Access::All) != Mode::Default || configuration->select(Mode::Default, Access::None) != Mode::Current) {
            return POLYGLUE_INTERNAL_ERROR;
        }

        polyglue_token owner{};
        const auto found = polyglue_service_get(polyglue_modes_interface_configuration_service_key(), &owner);

        if (found != POLYGLUE_OK) {
            return found;
        }

        polyglue_modes_value_envelope output{};
        polyglue_modes_value_envelope input{{42, POLYGLUE_MODES_FLAGS_ACCESS_NONE}};
        const auto rejected = polyglue_modes_call_configuration_configure(owner, input, &output, nullptr);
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
        polyglue::ServiceRegistry::set<modes::Configuration>(std::make_shared<modes::NativeConfiguration>());
        return polyglue::Status::Ok;
    }

    static polyglue::Status verifyConfigurationService() {
        return polyglue::StatusCode::from(modes::ConfigurationChecks::verify());
    }
};

}  // namespace modes

extern "C" polyglue_status set_cpp_configuration_service(void) {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(modes::Exports::setCppConfigurationService));
}

extern "C" polyglue_status verify_configuration_service(void) {
    return polyglue::StatusCode::code(polyglue::StatusGuard::run(modes::Exports::verifyConfigurationService));
}

extern "C" polyglue_status get_configuration_service(polyglue_token* owner) {
    return owner == nullptr ? POLYGLUE_INVALID_ARGUMENT : polyglue_service_get(polyglue_modes_interface_configuration_service_key(), owner);
}
