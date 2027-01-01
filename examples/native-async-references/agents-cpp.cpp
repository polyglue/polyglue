#include <agents/Agent.hpp>
#include <agents/Broker.hpp>
#include <agents/Crew.hpp>
#include <agents/Gap.hpp>
#include <agents/Lead.hpp>
#include <agents/Scout.hpp>
#include <agents/Team.hpp>

#include <polyglue/service-registry.hpp>

#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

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

// A worker sends teams as demand arrives and drops its own agents after each send, so each item must hold the agent of its team.
class Scout final : public agents::Scout {
   public:
    using Teams = decltype(std::declval<agents::Scout&>().teams());

    ~Scout() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    Teams teams() override {
        auto [producer, source] = Teams::create(2);
        // clang-format off
        workers.emplace_back([producer = std::move(producer)]() mutable {
            for (const auto* name : {"Ada", "Bo"}) {
                CHECK(producer.send(agents::Team{std::make_shared<Agent>(name), std::string(name) + " team"}) == polyglue::Status::Ok);
            }

            CHECK(producer.end() == polyglue::Status::Ok);
        });
        // clang-format on
        return std::move(source);
    }

   private:
    std::vector<std::thread> workers;
};

// The broker returns its own agents and keeps an introduced agent until it completes later.
class Broker final : public agents::Broker {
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

// The crew keeps each operation open and completes it later with the value it received, after the caller dropped its own references.
class Crew final : public agents::Crew {
   public:
    using Agents = std::vector<std::shared_ptr<agents::Agent>>;
    using Roster = std::map<std::string, std::shared_ptr<agents::Agent>>;
    using Settled = polyglue::Result<agents::Team, agents::Gap>;

    void gather(Agents members, polyglue::Completion<Agents> completion) override {
        gathered = std::move(members);
        gathering.emplace(std::move(completion));
    }

    void form(agents::Team team, polyglue::Completion<agents::Team> completion) override {
        formed = std::move(team);
        forming.emplace(std::move(completion));
    }

    void pick(std::optional<std::shared_ptr<agents::Agent>> agent, polyglue::Completion<std::optional<std::shared_ptr<agents::Agent>>> completion) override {
        CHECK(completion.complete(std::move(agent)) == polyglue::Status::Ok);
    }

    void roster(Roster members, polyglue::Completion<Roster> completion) override {
        CHECK(completion.complete(std::move(members)) == polyglue::Status::Ok);
    }

    void settle(Settled team, polyglue::Completion<Settled> completion) override {
        CHECK(completion.complete(std::move(team)) == polyglue::Status::Ok);
    }

    void assign(agents::Lead lead, polyglue::Completion<agents::Lead> completion) override {
        CHECK(completion.complete(std::move(lead)) == polyglue::Status::Ok);
    }

    // Completes the pending operations and drops every reference the crew held, so only the completed results keep the agents alive.
    void finish() {
        CHECK(gathering->complete(std::move(gathered)) == polyglue::Status::Ok);
        CHECK(forming->complete(std::move(formed)) == polyglue::Status::Ok);
        gathering.reset();
        forming.reset();
        gathered.clear();
        formed = {};
    }

   private:
    Agents gathered;
    agents::Team formed;
    std::optional<polyglue::Completion<Agents>> gathering;
    std::optional<polyglue::Completion<agents::Team>> forming;
};

// Agents inside lists, records, optionals, maps, results and variants stay alive until each async operation ends.
class CrewCheck final {
   public:
    static void run() {
        const auto crew = std::make_shared<Crew>();
        polyglue::ServiceRegistry::set<agents::Crew>(crew);
        const auto client = polyglue::ServiceRegistry::get<agents::Crew>();

        auto [gathered, formed] = [&] {
            Crew::Agents members{std::make_shared<Agent>("Cy"), std::make_shared<Agent>("Di")};
            return std::pair{client->gather(members), client->form(agents::Team{std::make_shared<Agent>("Ed"), "night"})};
        }();
        crew->finish();
        const auto members = gathered.get();
        const auto team = formed.get();
        CHECK(members.size() == 2 && members[0]->name() == "Cy" && members[1]->name() == "Di");
        CHECK(team.lead->name() == "Ed" && team.name == "night");

        const auto picked = client->pick(std::make_shared<Agent>("Fay")).get();
        CHECK(picked.has_value() && (*picked)->name() == "Fay");
        CHECK(!client->pick(std::nullopt).get().has_value());

        const auto roster = client->roster(Crew::Roster{{"lead", std::make_shared<Agent>("Gus")}}).get();
        CHECK(roster.size() == 1 && roster.at("lead")->name() == "Gus");

        const auto settled = client->settle(Crew::Settled::success(agents::Team{std::make_shared<Agent>("Hal"), "day"})).get();
        CHECK(settled.isSuccess() && settled.value().lead->name() == "Hal");
        CHECK(!client->settle(Crew::Settled::failure(agents::Gap::Missing)).get().isSuccess());

        const auto lead = client->assign(agents::Lead{agents::Lead::Solo{std::make_shared<Agent>("Ivy")}}).get();
        CHECK(std::get<agents::Lead::Solo>(lead.value).value->name() == "Ivy");
        CHECK(std::holds_alternative<agents::Lead::Vacant>(client->assign(agents::Lead{agents::Lead::Vacant{}}).get().value));
        const auto board = client->assign(agents::Lead{agents::Lead::Board{{{"desk", std::make_shared<Agent>("Jo")}}}}).get();
        CHECK(std::get<agents::Lead::Board>(board.value).value.at("desk")->name() == "Jo");
        const auto tiers = client->assign(agents::Lead{agents::Lead::Tiers{{{std::make_shared<Agent>("Lu")}, {}}}}).get();
        CHECK(std::get<agents::Lead::Tiers>(tiers.value).value.front().front()->name() == "Lu");
        const auto pick = client->assign(agents::Lead{agents::Lead::Pick{polyglue::Result<std::shared_ptr<agents::Agent>, agents::Gap>::success(std::make_shared<Agent>("Mo"))}}).get();
        CHECK(std::get<agents::Lead::Pick>(pick.value).value.value()->name() == "Mo");
        const auto gap = client->assign(agents::Lead{agents::Lead::Pick{polyglue::Result<std::shared_ptr<agents::Agent>, agents::Gap>::failure(agents::Gap::Missing)}}).get();
        CHECK(std::get<agents::Lead::Pick>(gap.value).value.error() == agents::Gap::Missing);

        polyglue::ServiceRegistry::clear<agents::Crew>();
    }
};

}  // namespace agents::check

using agents::check::Agent;
using agents::check::Broker;
using agents::check::CrewCheck;
using agents::check::Scout;

// References cross async calls in both directions, are retained until execution ends and keep their identity.
int main() {
    const auto broker = std::make_shared<Broker>();
    polyglue::ServiceRegistry::set<agents::Broker>(broker);

    {
        const auto client = polyglue::ServiceRegistry::get<agents::Broker>();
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
    polyglue::ServiceRegistry::clear<agents::Broker>();
    polyglue::ServiceRegistry::set<agents::Scout>(std::make_shared<Scout>());

    {
        auto teams = polyglue::ServiceRegistry::get<agents::Scout>()->teams().subscribe();
        teams.request(2);
        const auto first = teams.next();
        const auto second = teams.next();
        CHECK(first && first->lead->name() == "Ada" && first->name == "Ada team" && second && second->lead->name() == "Bo" && !teams.next());
    }

    polyglue::ServiceRegistry::clear<agents::Scout>();
    CrewCheck::run();
    std::puts("C++ async references passed");
}
