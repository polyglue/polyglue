#ifndef TOUR_GUIDE_HPP
#define TOUR_GUIDE_HPP

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <tour/Editor.hpp>
#include <tour/Found.hpp>
#include <tour/Guide.hpp>
#include <tour/Mover.hpp>
#include <tour/Renamer.hpp>
#include <tour/Stop.hpp>
#include <tour/Trip.hpp>
#include <tour/Watcher.hpp>
#include <utility>
#include <vector>

namespace tour::check {

// A guide written with the app's own types. Every value it takes from C and returns to C crosses through the adapters.
class TourGuide final : public Guide {
   public:
    using PositionStream = decltype(std::declval<Guide&>().route(0));
    using AddressStream = decltype(std::declval<Guide&>().visited({}));

    ~TourGuide() override {
        for (auto& worker : workers) {
            worker.join();
        }
    }

    app::Address echo(app::Address address) override { return address; }

    Trip plan(Trip trip) override {
        trip.stops.push_back({{10.0, 20.0}, extended(trip.stops.front().address)});
        return trip;
    }

    Found find(Found found) override { return found; }

    polyglue::Result<app::Address, app::Nickname> check(std::map<std::string, app::Address> addresses) override {
        using Checked = polyglue::Result<app::Address, app::Nickname>;
        const auto home = addresses.find("home");
        return home == addresses.end() ? Checked::failure(app::Nickname("nobody lives at a street that is not in the map")) : Checked::success(home->second);
    }

    void later(Trip trip, polyglue::Completion<Trip> completion) override { completion.complete(plan(std::move(trip))); }

    void rename(app::Nickname name, polyglue::Completion<app::Nickname> completion) override { completion.complete(app::Nickname(name.text() + ", who has a longer name now")); }

    app::Position move(Mover mover, app::Position position, app::Address address) override { return mover(position, std::move(address)); }

    std::optional<app::Nickname> relabel(Renamer renamer, app::Nickname name, std::vector<app::Address> addresses) override { return renamer(std::move(name), std::move(addresses)); }

    Editor editor() override {
        // clang-format off
        return [](Stop stop) { return Stop{stop.position, extended(stop.address)}; };
        // clang-format on
    }

    Watcher watch(Watcher watcher) override { return watcher; }

    PositionStream route(int32_t count) override {
        auto [producer, source] = PositionStream::create(4);

        // clang-format off
        workers.emplace_back([count, producer = std::move(producer)]() mutable {
            for (int32_t index = 0; index < count; ++index) {
                (void)producer.send({index * 45.0, 0.5});
            }

            (void)producer.end();
        });
        // clang-format on

        return std::move(source);
    }

    AddressStream visited(std::vector<app::Address> addresses) override {
        auto [producer, source] = AddressStream::create(4);

        // clang-format off
        workers.emplace_back([addresses = std::move(addresses), producer = std::move(producer)]() mutable {
            for (const auto& address : addresses) {
                (void)producer.send(extended(address));
            }

            (void)producer.end();
        });
        // clang-format on

        return std::move(source);
    }

    static app::Address extended(const app::Address& address) {
        auto labels = address.labels();
        labels.push_back("a label that does not fit in a small string");
        return {address.street() + ", on the other side of the river", std::move(labels)};
    }

   private:
    std::vector<std::thread> workers;
};

}  // namespace tour::check

#endif
