#include <cstdlib>
#include <memory>

#include "polyglue-native.hpp"

namespace app::async_example::check {

class Selector final : public app::async_example::ModeSelector::Provider {
   public:
    app::async_example::Selection choose(int16_t count, app::async_example::Selection selection) override {
        if (count <= 0) {
            std::abort();
        }

        return selection;
    }

    void update(app::async_example::Mode mode, app::async_example::Access access, polyglue::Completion<app::async_example::Access> completion) override {
        if (mode != app::async_example::Mode::Current || completion.complete(access) != polyglue::Status::Ok) {
            std::abort();
        }
    }
};

}  // namespace app::async_example::check

using app::async_example::check::Selector;

int main() {
    using app::async_example::Access;
    using app::async_example::Mode;
    using app::async_example::ModeSelector;
    constexpr auto combined = Access::Remote | Access::Read;
    static_assert(combined == Access::Combined && combined.bits() == UINT32_C(2147483649));
    static_assert((combined & Access::Remote) == Access::Remote);
    static_assert((combined ^ Access::Read) == Access::Remote && ~Access::Read == Access::Remote);
    static_assert(Access{}.bits() == 0);

    try {
        (void)Access::fromBits(2);
        return 1;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::InvalidArgument) {
            return 1;
        }
    }

    polyglue_token context{};
    polyglue_token owner{};
    std::unique_ptr<ModeSelector::Provider> provider = std::make_unique<Selector>();

    if (polyglue_context_open(&context) != POLYGLUE_OK || ModeSelector::bind(context, provider, &owner) != POLYGLUE_OK) {
        return 1;
    }

    auto client = ModeSelector::connect(owner);
    const auto returned = client->choose(1, {{Mode::Default, combined}});

    if (returned.choice.mode != Mode::Default || returned.choice.access != combined || client->update(Mode::Current, Access::Remote).get() != Access::Remote) {
        return 1;
    }

    try {
        (void)client->update(static_cast<Mode>(0), Access::Read);
        return 1;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::InvalidArgument) {
            return 1;
        }
    }

    client.reset();
    return polyglue_provider_release(owner) == POLYGLUE_OK && polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK ? 0 : 1;
}
