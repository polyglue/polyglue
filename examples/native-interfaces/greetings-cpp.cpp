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
    explicit LocalGreeter(std::string prefix) : prefix_(std::move(prefix)) { ++live_greeters; }
    ~LocalGreeter() override { --live_greeters; }

    std::string greet(std::string name) override { return prefix_ + ", " + name; }

   private:
    std::string prefix_;
};

class Registry final : public greetings::Registry {
   public:
    std::shared_ptr<greetings::Greeter> create(std::string prefix) override { return std::make_shared<LocalGreeter>(std::move(prefix)); }
    std::shared_ptr<greetings::Greeter> relay(std::shared_ptr<greetings::Greeter> greeter) override { return greeter; }
    std::string describe(std::shared_ptr<greetings::Greeter> greeter, std::string name) override { return greeter->greet(std::move(name)); }
    greetings::Badge wrap(std::shared_ptr<greetings::Greeter> greeter, std::string label) override { return greetings::Badge{std::move(label), std::move(greeter)}; }
    std::string open(greetings::Badge badge, std::string name) override { return badge.label + ": " + badge.owner->greet(std::move(name)); }
};

pg_status PG_CALL c_greet(void*, pg_bytes_view name, polyglue_submit_pg_greetings_call_greeter_greet submit, void* result_cookie) {
    ++c_greeter_calls;
    const std::string text = "C greets " + std::string(reinterpret_cast<const char*>(name.data), static_cast<std::size_t>(name.size));
    return submit(result_cookie, pg_bytes_view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
}

void PG_CALL c_destroy(void*) {
    ++c_greeter_destroys;
}

void test_references_cross_through_the_c_abi(pg_token context, pg_token registry_owner) {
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

    static const pg_greetings_interface_greeter_table table = {{PG_ABI_VERSION, sizeof(pg_greetings_interface_greeter_table)}, c_greet};
    pg_token c_owner{};
    CHECK(pg_greetings_interface_greeter_bind(context, &table, nullptr, c_destroy, &c_owner) == PG_OK);

    {
        const auto foreign = greetings::detail::import_pg_greetings_interface_greeter(c_owner);
        CHECK(dynamic_cast<LocalGreeter*>(foreign.get()) == nullptr);
        CHECK(pg_provider_release(c_owner) == PG_OK);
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
        CHECK(error.status() == PG_INVALID_ARGUMENT);
    }
}

void test_c_callers_own_returned_references(pg_token registry_owner) {
    const std::string prefix = "C caller";
    pg_token greeter{};
    CHECK(pg_greetings_call_registry_create(registry_owner, pg_bytes_view{reinterpret_cast<const std::uint8_t*>(prefix.data()), prefix.size()}, &greeter) == PG_OK);
    CHECK(live_greeters == 1);

    pg_token relayed{};
    CHECK(pg_greetings_call_registry_relay(registry_owner, greeter, &relayed) == PG_OK);
    CHECK(pg_greetings_call_registry_relay(registry_owner, pg_token{}, &relayed) == PG_INVALID_ARGUMENT);
    pg_provider_clear(&greeter);
    CHECK(live_greeters == 1);
    pg_provider_clear(&relayed);
    CHECK(live_greeters == 0);
}

}  // namespace

int main() {
    pg_token context{};
    CHECK(pg_context_open(&context) == PG_OK);

    pg_token registry_owner{};
    auto registry = std::unique_ptr<greetings::Registry>(std::make_unique<Registry>());
    CHECK(greetings::Registry::bind(context, registry, &registry_owner) == PG_OK && !registry);

    test_references_cross_through_the_c_abi(context, registry_owner);
    CHECK(live_greeters == 0);
    test_c_callers_own_returned_references(registry_owner);

    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(pg_provider_release(registry_owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK);
    CHECK(pg_context_release(context) == PG_OK);
    std::puts("Interface references passed");
}
