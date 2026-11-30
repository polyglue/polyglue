#include "polyglue-native.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace {

int live_greeters = 0;
int c_greeter_calls = 0;
int c_greeter_destroys = 0;

class LocalGreeter final : public greetings::Greeter {
   public:
    explicit LocalGreeter(std::string prefix) : storedPrefix(std::move(prefix)) { ++live_greeters; }
    ~LocalGreeter() override { --live_greeters; }

    std::string greet(std::string name) override { return storedPrefix + ", " + name; }

   private:
    std::string storedPrefix;
};

class Registry final : public greetings::Registry {
   public:
    std::shared_ptr<greetings::Greeter> create(std::string prefix) override { return std::make_shared<LocalGreeter>(std::move(prefix)); }
    std::shared_ptr<greetings::Greeter> relay(std::shared_ptr<greetings::Greeter> greeter) override { return greeter; }
    std::string describe(std::shared_ptr<greetings::Greeter> greeter, std::string name) override { return greeter->greet(std::move(name)); }
    greetings::Badge wrap(std::shared_ptr<greetings::Greeter> greeter, std::string label) override { return greetings::Badge{std::move(label), std::move(greeter)}; }
    std::string open(greetings::Badge badge, std::string name) override { return badge.label + ": " + badge.owner->greet(std::move(name)); }
};

polyglue_status POLYGLUE_CALL c_greet(void*, polyglue_bytes_view name, polyglue_submit_polyglue_greetings_call_greeter_greet submit, void* result_cookie) {
    ++c_greeter_calls;
    const std::string text = "C greets " + std::string(reinterpret_cast<const char*>(name.data), static_cast<std::size_t>(name.size));
    return submit(result_cookie, polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
}

void POLYGLUE_CALL c_destroy(void*) {
    ++c_greeter_destroys;
}

void test_references_cross_through_the_c_abi(polyglue_token context, polyglue_token registry_owner) {
    const auto registry = greetings::Registry::connect(registry_owner);

    const auto created = registry->create("Hello");
    CHECK(dynamic_cast<LocalGreeter*>(created.get()) != nullptr);
    CHECK(created->greet("Ana") == "Hello, Ana");

    const auto local = std::make_shared<LocalGreeter>("Hi");
    CHECK(registry->relay(local) == local);
    CHECK(registry->describe(local, "Bo") == "Hi, Bo");

    const auto badge = registry->wrap(local, "staff");
    CHECK(badge.label == "staff" && badge.owner == local);
    CHECK(registry->open(badge, "Cy") == "staff: Hi, Cy");

    static const polyglue_greetings_interface_greeter_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_greetings_interface_greeter_table)}, c_greet};
    polyglue_token c_owner{};
    CHECK(polyglue_greetings_interface_greeter_bind(context, &table, nullptr, c_destroy, &c_owner) == POLYGLUE_OK);

    {
        const auto foreign = greetings::detail::import_polyglue_greetings_interface_greeter(c_owner);
        CHECK(dynamic_cast<LocalGreeter*>(foreign.get()) == nullptr);
        CHECK(polyglue_provider_release(c_owner) == POLYGLUE_OK);
        CHECK(registry->describe(foreign, "Di") == "C greets Di");

        for (int crossing = 0; crossing < 1000; ++crossing) {
            const auto relayed = registry->relay(foreign);
            CHECK(relayed->greet("Ed") == "C greets Ed");
        }

        CHECK(c_greeter_destroys == 0);
    }

    CHECK(c_greeter_destroys == 1 && c_greeter_calls == 1001);

    try {
        (void)registry->relay(nullptr);
        CHECK(false);
    } catch (const polyglue::RuntimeError& error) {
        CHECK(error.status() == POLYGLUE_INVALID_ARGUMENT);
    }
}

void test_c_callers_own_returned_references(polyglue_token registry_owner) {
    const std::string prefix = "C caller";
    polyglue_token greeter{};
    CHECK(polyglue_greetings_call_registry_create(registry_owner, polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(prefix.data()), prefix.size()}, &greeter) == POLYGLUE_OK);
    CHECK(live_greeters == 1);

    polyglue_token relayed{};
    CHECK(polyglue_greetings_call_registry_relay(registry_owner, greeter, &relayed) == POLYGLUE_OK);
    CHECK(polyglue_greetings_call_registry_relay(registry_owner, polyglue_token{}, &relayed) == POLYGLUE_INVALID_ARGUMENT);
    polyglue_provider_clear(&greeter);
    CHECK(live_greeters == 1);
    polyglue_provider_clear(&relayed);
    CHECK(live_greeters == 0);
}

}  // namespace

int main() {
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);

    polyglue_token registry_owner{};
    auto registry = std::unique_ptr<greetings::Registry>(std::make_unique<Registry>());
    CHECK(greetings::Registry::bind(context, registry, &registry_owner) == POLYGLUE_OK && !registry);

    test_references_cross_through_the_c_abi(context, registry_owner);
    CHECK(live_greeters == 0);
    test_c_callers_own_returned_references(registry_owner);

    CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_provider_release(registry_owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("Interface references passed");
}
