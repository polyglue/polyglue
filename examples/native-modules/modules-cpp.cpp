#include <app/repository/repository.hpp>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/service-registry.hpp>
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

namespace repository::check {

class Clock final : public app::domain::Clock {
   public:
    int64_t now() override { return 42; }
};

// A stopwatch of the repository module, which C++ also passes as the domain module's clock.
class Stopwatch final : public repository::Stopwatch {
   public:
    int64_t now() override { return 7; }
    int64_t elapsed() override { return 3; }
};

using Updates = decltype(std::declval<repository::Users&>().updates());

class Users final : public repository::Users {
   public:
    app::domain::User find(uint64_t id) override { return {id, "Bo", true}; }
    app::domain::Role save(repository::Account account) override { return account.owner.active ? app::domain::Role::Admin : app::domain::Role::Member; }
    std::shared_ptr<app::domain::Clock> clock() override { return storedClock; }
    std::shared_ptr<repository::Stopwatch> stopwatch() override { return std::make_shared<Stopwatch>(); }
    app::domain::Tally<int32_t> visit(app::domain::Tally<int32_t> score) override { return {score.value, score.visits + 1}; }
    app::domain::Tally<repository::Account> recount(app::domain::Tally<repository::Account> tally) override { return {tally.value, tally.visits + 1}; }
    app::domain::Tally<std::shared_ptr<app::domain::Clock>> relay(app::domain::Tally<std::shared_ptr<app::domain::Clock>> tally) override { return {tally.value, tally.visits + 1}; }
    app::domain::Tally<polyglue::DataRef> stamp(app::domain::Tally<polyglue::DataRef> tally) override { return {tally.value, tally.visits + 1}; }
    app::domain::Tally<std::optional<repository::Account>> latest(app::domain::Tally<std::vector<repository::Account>> history) override { return {history.value.empty() ? std::nullopt : std::optional<repository::Account>(history.value.back()), history.visits}; }

    // A stream of another module's record type ends at once.
    Updates updates() override {
        auto [producer, source] = Updates::create();
        CHECK(producer.end() == polyglue::Status::Ok);
        return std::move(source);
    }

   private:
    std::shared_ptr<app::domain::Clock> storedClock = std::make_shared<Clock>();
};

}  // namespace repository::check

using repository::check::Users;

// A C++ caller of the repository module receives the domain module's own C++ types.
int main() {
    polyglue::ServiceRegistry::set<repository::Users>(std::make_shared<Users>());

    {
        const auto users = polyglue::ServiceRegistry::get<repository::Users>();
        const app::domain::User user = users->find(5);
        CHECK(user.id == 5 && user.name == "Bo" && user.active);
        CHECK(users->save({user, app::domain::Role::Member}) == app::domain::Role::Admin);
        CHECK(users->clock()->now() == 42);
        // The domain module owns the generic instance, and its specialize name is the same type.
        const app::domain::Score counted = users->visit({80, 2});
        CHECK(counted.value == 80 && counted.visits == 3);
        // The repository module creates this instance from the domain module's generic record.
        const app::domain::Tally<repository::Account> recounted = users->recount({{user, app::domain::Role::Member}, 4});
        CHECK(recounted.visits == 5 && recounted.value.owner.name == "Bo");
        // Instances over a list and an optional of records carry the elements through the C ABI.
        const auto last = users->latest({{{user, app::domain::Role::Member}, {user, app::domain::Role::Admin}}, 2});
        CHECK(last.visits == 2 && last.value.has_value() && last.value->role == app::domain::Role::Admin);
        CHECK(!users->latest({{}, 0}).value.has_value());
        const auto relayed = users->relay({users->clock(), 1});
        CHECK(relayed.visits == 2 && relayed.value->now() == 42);
        // An instance over a DataRef carries the shared buffer through the C ABI.
        const std::vector<std::uint8_t> bytes{1, 2, 3};
        const auto stamped = users->stamp({polyglue::DataRef::copy(bytes), 1});
        CHECK(stamped.visits == 2 && stamped.value.bytes() == bytes);
        // A stopwatch set as the domain module's clock binds with its own table, so a cast through the C ABI still finds it.
        polyglue::ServiceRegistry::set<app::domain::Clock>(users->stopwatch());
        const auto clock = polyglue::ServiceRegistry::get<app::domain::Clock>();
        const auto stopwatch = repository::Stopwatch::cast(clock);
        CHECK(clock->now() == 7 && stopwatch && stopwatch->elapsed() == 3);
        polyglue::ServiceRegistry::clear<app::domain::Clock>();
        auto updates = users->updates().subscribe();
        updates.request(1);
        CHECK(!updates.next());
    }

    polyglue::ServiceRegistry::clear<repository::Users>();
    std::puts("C++ modules passed");
}
