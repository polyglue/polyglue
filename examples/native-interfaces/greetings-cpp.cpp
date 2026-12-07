#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

#include "greetings-c.h"
#include "greetings.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace greetings::check {

int liveGreeters = 0;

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
        CHECK(greetings_check_set_c_greeter() == 0);

        {
            const auto foreign = polyglue::ServiceRegistry::get<greetings::Greeter>();
            CHECK(dynamic_cast<LocalGreeter*>(foreign.get()) == nullptr);
            CHECK(registry->describe(foreign, "Di") == "C greets Di");

            for (int crossing = 0; crossing < 1000; ++crossing) {
                const auto relayed = registry->relay(foreign);
                CHECK(relayed->greet("Ed") == "C greets Ed");
            }

            CHECK(greetings_check_c_greeter_destroys() == 0);
        }

        polyglue::ServiceRegistry::clear<greetings::Greeter>();
        CHECK(greetings_check_c_greeter_destroys() == 1 && greetings_check_c_greeter_calls() == 1001);

        try {
            (void)registry->relay(nullptr);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }
    }

    static void testCCallersOwnReturnedReferences() {
        CHECK(greetings_check_c_caller_create() == 0);
        CHECK(liveGreeters == 1);
        CHECK(greetings_check_c_caller_release() == 0);
        CHECK(liveGreeters == 0);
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
