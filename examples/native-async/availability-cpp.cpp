#include <cstdlib>
#include <memory>

#include "async-example.hpp"

#include <polyglue/service-registry.hpp>

namespace app::async_example::check {

class Selector final : public app::async_example::AvailabilitySelector::Provider {
   public:
    app::async_example::Selection choose(int16_t count, app::async_example::Selection selection) override {
        if (count <= 0) {
            std::abort();
        }

        return selection;
    }

    void update(app::async_example::Availability availability, app::async_example::Sharing sharing, polyglue::Completion<app::async_example::Sharing> completion) override {
        if (availability != app::async_example::Availability::Current || completion.complete(sharing) != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

}  // namespace app::async_example::check

using app::async_example::check::Selector;

int main() {
    using app::async_example::Sharing;
    using app::async_example::Availability;
    using app::async_example::AvailabilitySelector;
    constexpr auto combined = Sharing::Remote | Sharing::Read;
    static_assert(combined == Sharing::Combined && combined.bits() == UINT32_C(2147483649));
    static_assert((combined & Sharing::Remote) == Sharing::Remote);
    static_assert((combined ^ Sharing::Read) == Sharing::Remote && ~Sharing::Read == Sharing::Remote);
    static_assert(Sharing{}.bits() == 0);

    try {
        (void)Sharing::fromBits(2);
        return 1;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::InvalidArgument) {
            return 1;
        }
    }

    polyglue::ServiceRegistry::set<AvailabilitySelector>(std::make_shared<Selector>());
    auto client = polyglue::ServiceRegistry::get<AvailabilitySelector>();
    const auto returned = client->choose(1, {{Availability::Default, combined}});

    if (returned.choice.availability != Availability::Default || returned.choice.sharing != combined || client->update(Availability::Current, Sharing::Remote).get() != Sharing::Remote) {
        return 1;
    }

    try {
        (void)client->update(static_cast<Availability>(0), Sharing::Read);
        return 1;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::InvalidArgument) {
            return 1;
        }
    }

    client.reset();
    polyglue::ServiceRegistry::clear<AvailabilitySelector>();
    return 0;
}
