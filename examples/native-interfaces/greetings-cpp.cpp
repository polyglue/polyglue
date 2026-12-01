#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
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
    static polyglue_status POLYGLUE_CALL cGreet(void*, polyglue_bytes_view name, polyglue_submit_polyglue_greetings_call_greeter_greet submit, void* resultCookie, [[maybe_unused]] polyglue_error_details** details) {
        ++cGreeterCalls;
        const std::string text = "C greets " + std::string(reinterpret_cast<const char*>(name.data), static_cast<std::size_t>(name.size));
        return submit(resultCookie, polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
    }

    static void POLYGLUE_CALL cDestroy(void*) {
        ++cGreeterDestroys;
    }

    static void testReferencesCrossThroughTheCAbi() {
        const auto registry = polyglue::ServiceRegistry::get<greetings::Registry>();

        const auto created = registry->create("Hello");
        CHECK(dynamic_cast<LocalGreeter*>(created.get()) != nullptr);
        CHECK(created->greet("Ana") == "Hello, Ana");

        const auto local = std::make_shared<LocalGreeter>("Hi");
        CHECK(registry->relay(local) == local);
        CHECK(registry->describe(local, "Bo") == "Hi, Bo");

        const auto badge = registry->wrap(local, "staff");
        CHECK(badge.label == "staff" && badge.owner == local);
        CHECK(registry->open(badge, "Cy") == "staff: Hi, Cy");

        // A C greeter sets its slot through the C ABI, and C++ reaches it like any other implementation.
        static const polyglue_greetings_interface_greeter_table table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_greetings_interface_greeter_table)}, cGreet};
        polyglue_token context{};
        polyglue_token cOwner{};
        CHECK(polyglue_runtime_context(&context) == POLYGLUE_OK);
        CHECK(polyglue_greetings_interface_greeter_bind(context, &table, nullptr, cDestroy, &cOwner) == POLYGLUE_OK);
        CHECK(polyglue_service_set(polyglue_greetings_interface_greeter_service_key(), cOwner) == POLYGLUE_OK);
        CHECK(polyglue_provider_release(cOwner) == POLYGLUE_OK);

        {
            const auto foreign = polyglue::ServiceRegistry::get<greetings::Greeter>();
            CHECK(dynamic_cast<LocalGreeter*>(foreign.get()) == nullptr);
            CHECK(registry->describe(foreign, "Di") == "C greets Di");

            for (int crossing = 0; crossing < 1000; ++crossing) {
                const auto relayed = registry->relay(foreign);
                CHECK(relayed->greet("Ed") == "C greets Ed");
            }

            CHECK(cGreeterDestroys == 0);
        }

        polyglue::ServiceRegistry::clear<greetings::Greeter>();
        CHECK(cGreeterDestroys == 1 && cGreeterCalls == 1001);

        try {
            (void)registry->relay(nullptr);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }
    }

    static void testCCallersOwnReturnedReferences() {
        polyglue_token registryOwner{};
        CHECK(polyglue_service_get(polyglue_greetings_interface_registry_service_key(), &registryOwner) == POLYGLUE_OK);
        const std::string prefix = "C caller";
        polyglue_token greeter{};
        CHECK(polyglue_greetings_call_registry_create(registryOwner, polyglue_bytes_view{reinterpret_cast<const std::uint8_t*>(prefix.data()), prefix.size()}, &greeter, nullptr) == POLYGLUE_OK);
        CHECK(liveGreeters == 1);

        polyglue_token relayed{};
        CHECK(polyglue_greetings_call_registry_relay(registryOwner, greeter, &relayed, nullptr) == POLYGLUE_OK);
        CHECK(polyglue_greetings_call_registry_relay(registryOwner, polyglue_token{}, &relayed, nullptr) == POLYGLUE_INVALID_ARGUMENT);
        polyglue_provider_clear(&greeter);
        CHECK(liveGreeters == 1);
        polyglue_provider_clear(&relayed);
        CHECK(liveGreeters == 0);
        CHECK(polyglue_provider_release(registryOwner) == POLYGLUE_OK);
    }
};

}  // namespace greetings::check

using greetings::check::liveGreeters;
using greetings::check::ReferenceChecks;
using greetings::check::Registry;

int main() {
    polyglue::ServiceRegistry::set<greetings::Registry>(std::make_shared<Registry>());
    ReferenceChecks::testReferencesCrossThroughTheCAbi();
    CHECK(liveGreeters == 0);
    ReferenceChecks::testCCallersOwnReturnedReferences();
    polyglue::ServiceRegistry::clear<greetings::Registry>();
    std::puts("Interface references passed");
}
