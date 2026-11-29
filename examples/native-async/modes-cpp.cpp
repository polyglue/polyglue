#include <cstdlib>
#include <memory>

#include "polyglue-native.hpp"

class Selector final : public async_example::ModeSelector::Provider {
   public:
    async_example::Selection choose(int16_t count, async_example::Selection selection) override {
        if (count <= 0) {
            std::abort();
        }

        return selection;
    }

    void update(async_example::Mode mode, async_example::Access access, polyglue::Completion<async_example::Access> completion) override {
        if (mode != async_example::Mode::Current || completion.complete(access) != PG_OK) {
            std::abort();
        }
    }
};

int main() {
    using async_example::Access;
    using async_example::Mode;
    using async_example::ModeSelector;
    constexpr auto combined = Access::Remote | Access::Read;
    static_assert(combined == Access::Combined && combined.bits() == UINT32_C(2147483649));
    static_assert((combined & Access::Remote) == Access::Remote);
    static_assert((combined ^ Access::Read) == Access::Remote && ~Access::Read == Access::Remote);
    static_assert(Access{}.bits() == 0);

    try {
        (void)Access::fromBits(2);
        return 1;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != PG_INVALID_ARGUMENT) {
            return 1;
        }
    }

    pg_token context{};
    pg_token owner{};
    std::unique_ptr<ModeSelector::Provider> provider = std::make_unique<Selector>();

    if (pg_context_open(&context) != PG_OK || ModeSelector::bind(context, provider, &owner) != PG_OK) {
        return 1;
    }

    auto client = ModeSelector::connect(context, owner);
    const auto returned = client->choose(1, {{Mode::Default, combined}});

    if (returned.choice.mode != Mode::Default || returned.choice.access != combined || client->update(Mode::Current, Access::Remote).get() != Access::Remote) {
        return 1;
    }

    try {
        (void)client->update(static_cast<Mode>(0), Access::Read);
        return 1;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != PG_INVALID_ARGUMENT) {
            return 1;
        }
    }

    client.reset();
    return pg_provider_release(owner) == PG_OK && pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK ? 0 : 1;
}
