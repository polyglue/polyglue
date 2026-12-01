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

namespace agents::check {

class Agent final : public agents::Agent {
   public:
    explicit Agent(std::string name) : storedName(std::move(name)) {}
    std::string name() override { return storedName; }

   private:
    std::string storedName;
};

// The broker returns its own agents and keeps an introduced agent until it completes later.
class Broker final : public agents::Broker::Provider {
   public:
    void hire(std::string name, polyglue::Completion<std::shared_ptr<agents::Agent>> completion) override {
        hired = std::make_shared<Agent>(std::move(name));
        CHECK(completion.complete(hired) == polyglue::Status::Ok);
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

}  // namespace agents::check

using agents::check::Agent;
using agents::check::Broker;

// References cross async calls in both directions, are retained until execution ends and keep their identity.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::make_unique<Broker>();
    auto* broker = implementation.get();
    std::unique_ptr<agents::Broker::Provider> bound = std::move(implementation);
    CHECK(agents::Broker::bind(context, bound, &owner) == POLYGLUE_OK);

    {
        const auto client = agents::Broker::connect(owner);
        const auto hired = client->hire("Ada").get();
        CHECK(hired.get() == broker->hired.get() && hired->name() == "Ada");

        auto introduced = [&] {
            auto local = std::make_shared<Agent>("Bo");
            auto future = client->introduce(local, "Hello");
            CHECK(broker->introduced.get() == local.get());
            return future;
        }();

        CHECK(broker->introduced->name() == "Bo");
        CHECK(broker->pending->complete(broker->pendingGreeting + " " + broker->introduced->name()) == polyglue::Status::Ok);
        broker->pending.reset();
        broker->introduced.reset();
        CHECK(introduced.get() == "Hello Bo");
    }

    broker->hired.reset();
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("C++ async references passed");
}
