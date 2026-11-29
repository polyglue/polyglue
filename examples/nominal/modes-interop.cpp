#include "modes-interop.h"

#include <memory>
#include <polyglue/runtime-error.hpp>

#include "polyglue-native.hpp"

namespace modes {

class NativeConfiguration final : public Configuration {
   public:
    Envelope configure(Envelope input) override { return input; }

    Mode invalidResult() override { return static_cast<Mode>(42); }

    Access invalidFlags() override { return Access::Read; }

    Mode select(Mode mode, Access access) override { return access == Access::None ? Mode::Current : mode; }
};

}  // namespace modes

extern "C" pg_status bind_cpp_configuration(pg_token context, pg_token* owner) {
    try {
        std::unique_ptr<modes::Configuration> provider = std::make_unique<modes::NativeConfiguration>();
        return modes::Configuration::bind(context, provider, owner);
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}

extern "C" pg_status verify_foreign_configuration(pg_token owner) {
    try {
        const auto configuration = modes::Configuration::connect(owner);
        const auto response = configuration->configure({{modes::Mode::Default, modes::Access::All}});

        if (response.settings.mode != modes::Mode::Default || response.settings.access.bits() != 2147483649u || configuration->invalidResult() != modes::Mode::Current) {
            return PG_INTERNAL_ERROR;
        }

        if (configuration->select(modes::Mode::Default, modes::Access::All) != modes::Mode::Default || configuration->select(modes::Mode::Default, modes::Access::None) != modes::Mode::Current) {
            return PG_INTERNAL_ERROR;
        }

        pg_modes_value_envelope output{};
        pg_modes_value_envelope input{{42, PG_MODES_FLAGS_ACCESS_NONE}};
        if (pg_modes_call_configuration_configure(owner, input, &output) != PG_INVALID_ARGUMENT) {
            return PG_INTERNAL_ERROR;
        }

        return PG_OK;
    } catch (const polyglue::RuntimeError& error) {
        return error.status();
    } catch (...) {
        return PG_INTERNAL_ERROR;
    }
}
