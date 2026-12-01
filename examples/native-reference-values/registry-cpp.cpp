#include "polyglue-native.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using registry::Failure;

namespace registry::check {

class Greeter final : public registry::Greeter {
   public:
    explicit Greeter(std::string prefix) : storedPrefix(std::move(prefix)) {}
    std::string greet(std::string name) override { return storedPrefix + name; }

   private:
    std::string storedPrefix;
};

class Registry final : public registry::Registry {
   public:
    std::optional<std::shared_ptr<registry::Greeter>> find(std::string name) override {
        if (name == "hello") {
            return hello;
        }

        return std::nullopt;
    }

    polyglue::Result<std::shared_ptr<registry::Greeter>, Failure> load(std::string name) override {
        if (name == "hello") {
            return polyglue::Result<std::shared_ptr<registry::Greeter>, Failure>::success(hello);
        }

        return polyglue::Result<std::shared_ptr<registry::Greeter>, Failure>::failure(Failure::Missing);
    }

    bool keep(std::optional<std::shared_ptr<registry::Greeter>> greeter) override {
        kept = greeter ? *greeter : nullptr;
        return greeter.has_value();
    }

    registry::Slot echo(registry::Slot slot) override { return slot; }
    std::vector<std::shared_ptr<registry::Greeter>> all() override { return {hello, hello}; }
    std::optional<registry::Slot> wrap(std::optional<registry::Slot> slot) override { return slot; }

    int32_t count(std::vector<std::shared_ptr<registry::Greeter>> greeters) override {
        received = greeters;
        return static_cast<int32_t>(greeters.size());
    }

    std::shared_ptr<registry::Greeter> hello = std::make_shared<Greeter>("Hello ");
    std::shared_ptr<registry::Greeter> kept;
    std::vector<std::shared_ptr<registry::Greeter>> received;
};

}  // namespace registry::check

using registry::check::Greeter;
using registry::check::Registry;

// Optional, Result and record-field references keep the provider, so a local object comes back as itself.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::make_unique<Registry>();
    auto* state = implementation.get();
    auto bound = std::unique_ptr<registry::Registry>(std::move(implementation));
    CHECK(registry::Registry::bind(context, bound, &owner) == POLYGLUE_OK);

    {
        const auto client = registry::Registry::connect(owner);
        const auto found = client->find("hello");
        CHECK(found && found->get() == state->hello.get() && (*found)->greet("Ana") == "Hello Ana");
        CHECK(!client->find("other"));

        const auto loaded = client->load("hello");
        CHECK(loaded.isSuccess() && loaded.value().get() == state->hello.get());
        const auto missing = client->load("other");
        CHECK(!missing.isSuccess() && missing.error() == Failure::Missing);

        const auto local = std::make_shared<Greeter>("Hi ");
        CHECK(client->keep(local) && state->kept.get() == local.get());
        CHECK(!client->keep(std::nullopt) && !state->kept);

        const auto slot = client->echo(registry::Slot{local, {local, state->hello}});
        CHECK(slot.greeter && slot.greeter->get() == local.get() && slot.team.size() == 2 && slot.team[0].get() == local.get() && slot.team[1].get() == state->hello.get());
        CHECK(!client->echo(registry::Slot{std::nullopt, {}}).greeter);

        const auto all = client->all();
        CHECK(all.size() == 2 && all[0].get() == state->hello.get() && all[1]->greet("Bo") == "Hello Bo");
        CHECK(client->count({local, local, state->hello}) == 3 && state->received[1].get() == local.get());
        state->received.clear();

        const auto wrapped = client->wrap(registry::Slot{local, {state->hello}});
        CHECK(wrapped && wrapped->greeter && wrapped->greeter->get() == local.get() && wrapped->team[0].get() == state->hello.get());
        CHECK(!client->wrap(std::nullopt));
    }

    state->hello.reset();
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ reference values passed");
}
