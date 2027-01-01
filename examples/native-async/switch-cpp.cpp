#include <cmath>
#include <cstdlib>
#include <limits>
#include <memory>

#include <async-example/SwitchReading.hpp>
#include <async-example/Toggle.hpp>

#include <polyglue/service-registry.hpp>

namespace app::async_example::check {

class ToggleProvider final : public app::async_example::Toggle {
   public:
    bool accepts(int32_t count, bool enabled) override { return count == 55 && enabled; }

    app::async_example::SwitchReading inspect(app::async_example::SwitchReading reading) override { return reading; }

    void apply(bool enabled, polyglue::Completion<bool> completion) override {
        if (completion.complete(!enabled) != polyglue::Status::Ok) {
            std::abort();
        }
    }

    void widen(float value, polyglue::Completion<double> completion) override {
        if (completion.complete(static_cast<double>(value)) != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

}  // namespace app::async_example::check

using app::async_example::check::ToggleProvider;

int main() {
    polyglue::ServiceRegistry::set<app::async_example::Toggle>(std::make_shared<ToggleProvider>());
    auto client = polyglue::ServiceRegistry::get<app::async_example::Toggle>();

    const auto reading = client->inspect({{true, 255}});

    if (!client->accepts(55, true) || client->accepts(55, false) || !reading.state.enabled || reading.state.level != 255 || client->apply(true).get() || !client->apply(false).get()) {
        return 1;
    }

    const auto subnormal = std::numeric_limits<float>::denorm_min();
    const auto zero = client->widen(-0.0f).get();

    if (zero != 0.0 || !std::signbit(zero) || client->widen(subnormal).get() != subnormal) {
        return 1;
    }

    client.reset();
    polyglue::ServiceRegistry::clear<app::async_example::Toggle>();
    return 0;
}
