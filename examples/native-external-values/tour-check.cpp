#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "tour-guide.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace tour::check {

class TourCheck {
   public:
    static void run() {
        polyglue::ServiceRegistry::set<Guide>(std::make_shared<TourGuide>());

        {
            const auto guide = polyglue::ServiceRegistry::get<Guide>();
            values(*guide);
            callbacks(*guide);
            streams(*guide);
            failures(*guide);
        }

        polyglue::ServiceRegistry::clear<Guide>();
    }

   private:
    // A representation that owns text and a list crosses alone and inside records, variants, lists, maps, optionals and results.
    static void values(Guide& guide) {
        const auto home = address("home");
        CHECK(guide.echo(home) == home);

        const Trip trip{app::Nickname("a nickname that does not fit in a small string"), {Stop{{1.0, 2.0}, address("first")}, Stop{{3.0, 4.0}, address("second")}}, home};
        checkPlan(guide.plan(trip), trip);
        checkPlan(guide.later(trip).get(), trip);
        CHECK(guide.rename(app::Nickname("Ann")).get().text() == "Ann, who has a longer name now");

        CHECK(std::get<Found::Place>(guide.find(Found{Found::Place{home}}).value).value == home);
        CHECK(std::get<Found::Person>(guide.find(Found{Found::Person{trip.name}}).value).value == trip.name);
        CHECK(std::holds_alternative<Found::Nothing>(guide.find(Found{Found::Nothing{}}).value));

        const auto checked = guide.check({{"home", home}, {"work", address("work")}});
        CHECK(checked.isSuccess() && checked.value() == home);
        CHECK(guide.check({}).error().text().starts_with("nobody lives"));
    }

    // Callbacks take and return the app's types in both directions, also from a record that keeps one.
    static void callbacks(Guide& guide) {
        const auto home = address("home");
        bool sawHome = false;

        // clang-format off
        const auto moved = guide.move([&](app::Position position, app::Address seen) { sawHome = seen == home; return app::Position{position.latitude + 1.0, position.longitude}; }, {1.0, 2.0}, home);
        const auto renamed = guide.relabel([](app::Nickname name, std::vector<app::Address> addresses) { return std::optional(app::Nickname(name.text() + " of " + addresses.back().street())); }, app::Nickname("Ann"), {home, address("work")});
        const auto unnamed = guide.relabel([](app::Nickname, std::vector<app::Address>) { return std::optional<app::Nickname>(); }, app::Nickname("Ann"), {});
        const auto watcher = guide.watch(Watcher{[](Stop stop) { return Stop{{stop.position.longitude, stop.position.latitude}, stop.address}; }});
        // clang-format on

        CHECK((sawHome && moved == app::Position{2.0, 2.0}));
        CHECK(renamed->text() == "Ann of " + address("work").street() && !unnamed.has_value());

        const Stop stop{{5.0, 6.0}, home};
        const auto edited = guide.editor()(stop);
        CHECK(edited.position == stop.position && edited.address == TourGuide::extended(home));

        const auto turned = watcher.onStop(stop);
        CHECK((turned.position == app::Position{6.0, 5.0} && turned.address == home));
    }

    static void streams(Guide& guide) {
        auto route = guide.route(3).subscribe();
        CHECK((*route.next() == app::Position{0.0, 0.5} && *route.next() == app::Position{45.0, 0.5} && *route.next() == app::Position{90.0, 0.5}));
        CHECK(!route.next().has_value());

        auto visited = guide.visited({address("first"), address("second")}).subscribe();
        CHECK(*visited.next() == TourGuide::extended(address("first")));
        CHECK(*visited.next() == TourGuide::extended(address("second")));
        CHECK(!visited.next().has_value());
    }

    // A value an adapter rejects fails the call on the side that converts it, at any depth.
    static void failures(Guide& guide) {
        const app::Address nowhere("", {});
        const app::Position outside{100.0, 0.0};

        // clang-format off
        rejects([&] { (void)guide.echo(nowhere); });
        rejects([&] { (void)guide.plan(Trip{app::Nickname("Ann"), {Stop{{1.0, 2.0}, nowhere}}, std::nullopt}); });
        rejects([&] { (void)guide.move([](app::Position position, app::Address) { return position; }, outside, address("home")); });
        rejects([&] { (void)guide.move([&](app::Position, app::Address) { return outside; }, {1.0, 2.0}, address("home")); });
        rejects([&] { (void)guide.editor()(Stop{outside, address("home")}); });
        // clang-format on
    }

    template <typename Call>
    static void rejects(Call call) {
        try {
            call();
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::ConversionFailed);
            return;
        }

        CHECK(false && "The adapter accepted a value it must reject");
    }

    static void checkPlan(const Trip& planned, const Trip& trip) {
        CHECK(planned.name == trip.name && planned.home == trip.home && planned.stops.size() == 3);
        CHECK(planned.stops[0].address == trip.stops[0].address && planned.stops[1].position == trip.stops[1].position);
        CHECK(planned.stops[2].address == TourGuide::extended(trip.stops[0].address));
    }

    static app::Address address(const std::string& name) { return {name + " street, with a name that does not fit in a small string", {name, "a label that does not fit in a small string"}}; }
};

}  // namespace tour::check

int main() {
    tour::check::TourCheck::run();
    std::puts("The tour crossed with the app's own types");
    return 0;
}
