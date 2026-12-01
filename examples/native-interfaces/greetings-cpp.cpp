#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

#include "polyglue-native.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace greetings::check {

int liveGreeters = 0;
int cGreeterCalls = 0;
int cGreeterDestroys = 0;

class LocalGreeter final : public greetings::Greeter {
   public:
    explicit LocalGreeter(std::string prefix) : storedPrefix(std::move(prefix)) { ++liveGreeters; }
    ~LocalGreeter() override { --liveGreeters; }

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

class ReferenceChecks {
   public:
    static polyglue_status POLYGLUE_CALL cGreet(void*, polyglue_bytes_view name, polyglue_submit_polyglue_greetings_call_greeter_greet submit, void* resultCookie) {
        ++cGreeterCalls;
        const std::string text = "C greets " + std::string(reinterpret_cast<const char*>(name.data), static_cast<std::size_t>(name.size));
        return submit(resultCookie, polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
    }

    static void POLYGLUE_CALL cDestroy(void*) {
        ++cGreeterDestroys;
    }

    static void testReferencesCrossThroughTheCAbi(polyglue_token context, polyglue_token registryOwner) {
        const auto registry = greetings::Registry::connect(registryOwner);

        const auto created = registry->create("Hello");
        CHECK(dynamic_cast<LocalGreeter*>(created.get()) != nullptr);
        CHECK(created->greet("Ana") == "Hello, Ana");

        const auto local = std::make_shared<LocalGreeter>("Hi");
        CHECK(registry->relay(local) == local);
        CHECK(registry->describe(local, "Bo") == "Hi, Bo");

        const auto badge = registry->wrap(local, "staff");
        CHECK(badge.label == "staff" && badge.owner == local);
        CHECK(registry->open(badge, "Cy") == "staff: Hi, Cy");

        static const polyglue_greetings_interface_greeter_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_greetings_interface_greeter_table)}, cGreet};
        polyglue_token cOwner{};
        CHECK(polyglue_greetings_interface_greeter_bind(context, &table, nullptr, cDestroy, &cOwner) == POLYGLUE_OK);

        {
            const auto foreign = greetings::detail::Bridge<polyglue_greetings_interface_greeter_table>::fromOwner(cOwner);
            CHECK(dynamic_cast<LocalGreeter*>(foreign.get()) == nullptr);
            CHECK(polyglue_provider_release(cOwner) == POLYGLUE_OK);
            CHECK(registry->describe(foreign, "Di") == "C greets Di");

            for (int crossing = 0; crossing < 1000; ++crossing) {
                const auto relayed = registry->relay(foreign);
                CHECK(relayed->greet("Ed") == "C greets Ed");
            }

            CHECK(cGreeterDestroys == 0);
        }

        CHECK(cGreeterDestroys == 1 && cGreeterCalls == 1001);

        try {
            (void)registry->relay(nullptr);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }
    }

    static void testCCallersOwnReturnedReferences(polyglue_token registryOwner) {
        const std::string prefix = "C caller";
        polyglue_token greeter{};
        CHECK(polyglue_greetings_call_registry_create(registryOwner, polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(prefix.data()), prefix.size()}, &greeter) == POLYGLUE_OK);
        CHECK(liveGreeters == 1);

        polyglue_token relayed{};
        CHECK(polyglue_greetings_call_registry_relay(registryOwner, greeter, &relayed) == POLYGLUE_OK);
        CHECK(polyglue_greetings_call_registry_relay(registryOwner, polyglue_token{}, &relayed) == POLYGLUE_INVALID_ARGUMENT);
        polyglue_provider_clear(&greeter);
        CHECK(liveGreeters == 1);
        polyglue_provider_clear(&relayed);
        CHECK(liveGreeters == 0);
    }
};

}  // namespace greetings::check

using greetings::check::Registry;
using greetings::check::liveGreeters;
using greetings::check::ReferenceChecks;

int main() {
    polyglue_token context{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);

    polyglue_token registryOwner{};
    auto registry = std::unique_ptr<greetings::Registry>(std::make_unique<Registry>());
    CHECK(greetings::Registry::bind(context, registry, &registryOwner) == POLYGLUE_OK && !registry);

    ReferenceChecks::testReferencesCrossThroughTheCAbi(context, registryOwner);
    CHECK(liveGreeters == 0);
    ReferenceChecks::testCCallersOwnReturnedReferences(registryOwner);

    CHECK(polyglue_context_close(context) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_provider_release(registryOwner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("Interface references passed");
}
