#include "polyglue-native.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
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

class Agent final : public agents::Agent {
   public:
    explicit Agent(std::string name) : name_(std::move(name)) {}
    std::string name() override { return name_; }

   private:
    std::string name_;
};

// The broker returns its own agents and keeps an introduced agent until it completes later.
class Broker final : public agents::Broker::Provider {
   public:
    void hire(std::string name, polyglue::Completion<std::shared_ptr<agents::Agent>> completion) override {
        hired = std::make_shared<Agent>(std::move(name));
        CHECK(completion.complete(hired) == PG_OK);
    }

    void introduce(std::shared_ptr<agents::Agent> agent, std::string greeting, polyglue::Completion<std::string> completion) override {
        introduced = std::move(agent);
        pendingGreeting = std::move(greeting);
        pending.emplace(std::move(completion));
    }

    std::shared_ptr<agents::Agent> hired;
    std::shared_ptr<agents::Agent> introduced;
    std::string pendingGreeting;
    std::optional<polyglue::Completion<std::string>> pending;
};

}  // namespace

// References cross async calls in both directions, are retained until execution ends and keep their identity.
int main() {
    pg_token context{};
    pg_token owner{};
    CHECK(pg_context_open(&context) == PG_OK);
    auto implementation = std::make_unique<Broker>();
    auto* broker = implementation.get();
    std::unique_ptr<agents::Broker::Provider> bound = std::move(implementation);
    CHECK(agents::Broker::bind(context, bound, &owner) == PG_OK);

    {
        const auto client = agents::Broker::connect(context, owner);
        const auto hired = client->hire("Ada").get();
        CHECK(hired.get() == broker->hired.get() && hired->name() == "Ada");

        auto introduced = [&] {
            auto local = std::make_shared<Agent>("Bo");
            auto future = client->introduce(local, "Hello");
            CHECK(broker->introduced.get() == local.get());
            return future;
        }();

        CHECK(broker->introduced->name() == "Bo");
        CHECK(broker->pending->complete(broker->pendingGreeting + " " + broker->introduced->name()) == PG_OK);
        broker->pending.reset();
        broker->introduced.reset();
        CHECK(introduced.get() == "Hello Bo");
    }

    broker->hired.reset();
    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    std::puts("C++ async references passed");
}
