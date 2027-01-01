#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <domain/Bell.hpp>
#include <domain/Clock.hpp>
#include <domain/Meter.hpp>
#include <domain/Notice.hpp>
#include <domain/Refund.hpp>
#include <domain/Role.hpp>
#include <domain/Score.hpp>
#include <domain/Shade.hpp>
#include <domain/Shipment.hpp>
#include <domain/Size.hpp>
#include <domain/Tally.hpp>
#include <domain/User.hpp>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/result.hpp>
#include <polyglue/service-registry.hpp>
#include <polyglue/weak-ref.hpp>
#include <repository/Account.hpp>
#include <repository/Catalog.hpp>
#include <repository/Constants.hpp>
#include <repository/Gauge.hpp>
#include <repository/Label.hpp>
#include <repository/Stopwatch.hpp>
#include <repository/Users.hpp>
#include <set>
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

using Changes = decltype(std::declval<app::domain::Meter&>().changes());
using Updates = decltype(std::declval<repository::Users&>().updates());

class Bell final : public app::domain::Bell {
   public:
    int32_t ring() override { return 4; }
};

class Catalog final : public repository::Catalog {
   public:
    int32_t sizes(std::set<app::domain::Size> values) override { return static_cast<int32_t>(values.size()); }
    int32_t weigh(std::map<std::string, app::domain::Shipment> shipments) override { return shipments.at("a").weight + shipments.at("b").weight; }
    int32_t settle(polyglue::Result<std::vector<app::domain::Refund>, std::string> refund) override { return refund.isSuccess() ? refund.value().at(0).amount : -1; }
    int32_t watch(polyglue::WeakRef<app::domain::Bell> bell) override { return bell.lock()->ring(); }
    int32_t notify(std::optional<app::domain::Notice> notice) override { return notice ? (*notice)(5) : 0; }
    repository::Label label() override { return repository::Label(); }
};

class Gauge final : public repository::Gauge {
   public:
    std::vector<app::domain::Refund> readings(std::optional<app::domain::Refund> first) override { return {first.value_or(app::domain::Refund{1}), {2}}; }
    polyglue::Result<std::vector<app::domain::Refund>, std::string> totals(std::map<std::string, app::domain::Refund> refunds) override { return polyglue::Result<std::vector<app::domain::Refund>, std::string>::success({refunds.at("a")}); }
    int32_t level() override { return 9; }

    Changes changes() override {
        auto [producer, source] = Changes::create();
        CHECK(producer.end() == polyglue::Status::Ok);
        return std::move(source);
    }
};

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

using repository::check::Bell;
using repository::check::Catalog;
using repository::check::Gauge;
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
        // Instances over a list and an optional of records carry the elements.
        const auto last = users->latest({{{user, app::domain::Role::Member}, {user, app::domain::Role::Admin}}, 2});
        CHECK(last.visits == 2 && last.value.has_value() && last.value->role == app::domain::Role::Admin);
        CHECK(!users->latest({{}, 0}).value.has_value());
        const auto relayed = users->relay({users->clock(), 1});
        CHECK(relayed.visits == 2 && relayed.value->now() == 42);
        // An instance over a DataRef carries the shared buffer.
        const std::vector<std::uint8_t> bytes{1, 2, 3};
        const auto stamped = users->stamp({polyglue::DataRef::copy(bytes), 1});
        CHECK(stamped.visits == 2 && stamped.value.bytes() == bytes);
        // A stopwatch set as the domain module's clock binds with its own table, so a cast still finds it.
        polyglue::ServiceRegistry::set<app::domain::Clock>(users->stopwatch());
        const auto clock = polyglue::ServiceRegistry::get<app::domain::Clock>();
        const auto stopwatch = std::dynamic_pointer_cast<repository::Stopwatch>(clock);
        CHECK(clock->now() == 7 && stopwatch && stopwatch->elapsed() == 3);
        polyglue::ServiceRegistry::clear<app::domain::Clock>();
        auto updates = users->updates().subscribe();
        updates.request(1);
        CHECK(!updates.next());
    }

    // Each domain type that the repository module names in one position alone keeps its own values.
    {
        polyglue::ServiceRegistry::set<repository::Catalog>(std::make_shared<Catalog>());
        const auto catalog = polyglue::ServiceRegistry::get<repository::Catalog>();
        CHECK(catalog->sizes({app::domain::Size::Small, app::domain::Size::Large}) == 2);
        CHECK(catalog->weigh({{"a", {1}}, {"b", {2}}}) == 3);
        CHECK(catalog->settle(polyglue::Result<std::vector<app::domain::Refund>, std::string>::success({{8}})) == 8);
        CHECK(catalog->notify([](int32_t code) { return code * 2; }) == 10 && catalog->notify(std::nullopt) == 0);

        // A weak reference to a service names the implementation that its slot holds.
        polyglue::ServiceRegistry::set<app::domain::Bell>(std::make_shared<Bell>());
        CHECK(catalog->watch(polyglue::WeakRef<app::domain::Bell>(polyglue::ServiceRegistry::get<app::domain::Bell>())) == 4);
        polyglue::ServiceRegistry::clear<app::domain::Bell>();

        const auto label = catalog->label();
        CHECK(label.shade == repository::DEFAULT_SHADE && label.accents.size() == 2 && label.accents[0] == app::domain::Shade::Light && label.text == "none");
        polyglue::ServiceRegistry::clear<repository::Catalog>();
    }

    // A derived interface answers the operations it inherits from the domain module.
    {
        polyglue::ServiceRegistry::set<repository::Gauge>(std::make_shared<Gauge>());
        const auto gauge = polyglue::ServiceRegistry::get<repository::Gauge>();
        const auto readings = gauge->readings(app::domain::Refund{5});
        CHECK(gauge->level() == 9 && readings.size() == 2 && readings[0].amount == 5 && gauge->readings(std::nullopt)[0].amount == 1);
        CHECK(gauge->totals({{"a", {6}}}).value().at(0).amount == 6);
        auto changes = gauge->changes().subscribe();
        changes.request(1);
        CHECK(!changes.next());
        polyglue::ServiceRegistry::clear<repository::Gauge>();
    }

    polyglue::ServiceRegistry::clear<repository::Users>();
    std::puts("C++ modules passed");
}
