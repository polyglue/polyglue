#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "doorbell.hpp"

#include <polyglue/service-registry.hpp>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using app::doorbell::Absence;
using app::doorbell::Doorbell;
using app::doorbell::Housemate;
using app::doorbell::Shift;
using polyglue::WeakRef;

namespace app::doorbell::check {

using Visitors = decltype(std::declval<Doorbell::Provider&>().visitors());
using Shifts = decltype(std::declval<Doorbell::Provider&>().shifts());

// A housemate answers with its base plus the length of what it is told.
class BaseHousemate final : public Housemate::Provider {
   public:
    explicit BaseHousemate(int32_t base) : storedBase(base) {}

    void answer(std::string text, polyglue::Completion<int32_t> completion) override {
        CHECK(completion.complete(storedBase + static_cast<int32_t>(text.size())) == polyglue::Status::Ok);
    }

   private:
    int32_t storedBase;
};

// The doorbell keeps only a weak reference, so a housemate whose owners are gone stops answering.
class WeakDoorbell final : public Doorbell::Provider {
   public:
    ~WeakDoorbell() override {
        for (auto& worker : storedWorkers) {
            worker.join();
        }
    }

    std::shared_ptr<Housemate> invite(int32_t base) override {
        return Housemate::wrap(std::make_shared<BaseHousemate>(base));
    }

    void remember(WeakRef<Housemate> housemate) override {
        storedHousemate = std::move(housemate);
    }

    int32_t ring(std::string text) override {
        const auto housemate = storedHousemate.lock();
        return housemate ? housemate->answer(std::move(text)).get() : -1;
    }

    WeakRef<Housemate> current() override {
        return storedHousemate;
    }

    Shift schedule(Shift shift) override {
        shift.name += "!";
        return shift;
    }

    // The doorbell keeps the housemates that still answer, in their order, and drops the expired ones.
    std::vector<WeakRef<Housemate>> gather(std::vector<WeakRef<Housemate>> housemates) override {
        std::vector<WeakRef<Housemate>> present;

        for (auto& housemate : housemates) {
            if (housemate.lock()) {
                present.push_back(std::move(housemate));
            }
        }

        return present;
    }

    // The doorbell remembers who lives in each room without keeping anyone alive.
    std::map<std::string, WeakRef<Housemate>> rooms(std::map<std::string, WeakRef<Housemate>> rooms) override {
        storedRooms = std::move(rooms);
        return storedRooms;
    }

    polyglue::Result<WeakRef<Housemate>, Absence> find(std::string room) override {
        const auto found = storedRooms.find(room);

        if (found == storedRooms.end() || !found->second.lock()) {
            return polyglue::Result<WeakRef<Housemate>, Absence>::failure(Absence::Away);
        }

        return polyglue::Result<WeakRef<Housemate>, Absence>::success(found->second);
    }

    // An async answer completes on another thread after the caller returned, so the weak values it carries must outlive the call.
    void knock(WeakRef<Housemate> housemate, polyglue::Completion<WeakRef<Housemate>> completion) override {
        // clang-format off
        storedWorkers.emplace_back([housemate = std::move(housemate), completion = std::move(completion)]() mutable {
            CHECK(completion.complete(std::move(housemate)) == polyglue::Status::Ok);
        });
        // clang-format on
    }

    void plan(Shift shift, polyglue::Completion<Shift> completion) override {
        shift.name += "?";

        // clang-format off
        storedWorkers.emplace_back([shift = std::move(shift), completion = std::move(completion)]() mutable {
            CHECK(completion.complete(std::move(shift)) == polyglue::Status::Ok);
        });
        // clang-format on
    }

    void seek(std::string room, polyglue::Completion<polyglue::Result<WeakRef<Housemate>, Absence>> completion) override {
        // clang-format off
        storedWorkers.emplace_back([answer = find(std::move(room)), completion = std::move(completion)]() mutable {
            CHECK(completion.complete(std::move(answer)) == polyglue::Status::Ok);
        });
        // clang-format on
    }

    // A stream sends its items from another thread, and each item keeps its own weak ticket until the reader clears it.
    Visitors visitors() override {
        auto [producer, source] = Visitors::create();

        // clang-format off
        storedWorkers.emplace_back([housemate = storedHousemate, producer = std::move(producer)]() mutable {
            CHECK(producer.send(housemate) == polyglue::Status::Ok && producer.send(housemate) == polyglue::Status::Ok);
            CHECK(producer.end() == polyglue::Status::Ok);
        });
        // clang-format on

        return std::move(source);
    }

    Shifts shifts() override {
        auto [producer, source] = Shifts::create();

        // clang-format off
        storedWorkers.emplace_back([housemate = storedHousemate, producer = std::move(producer)]() mutable {
            CHECK(producer.send(Shift{"night", housemate, housemate}) == polyglue::Status::Ok);
            CHECK(producer.end() == polyglue::Status::Ok);
        });
        // clang-format on

        return std::move(source);
    }

   private:
    WeakRef<Housemate> storedHousemate;
    std::map<std::string, WeakRef<Housemate>> storedRooms;
    std::vector<std::thread> storedWorkers;
};

class DoorbellChecks {
   public:
    static void verify() {
        polyglue::ServiceRegistry::set<Doorbell>(std::make_shared<WeakDoorbell>());
        const auto doorbell = polyglue::ServiceRegistry::get<Doorbell>();
        auto housemate = doorbell->invite(10);
        const WeakRef<Housemate> weak(housemate);

        doorbell->remember(weak);
        CHECK(doorbell->ring("abc") == 13);
        CHECK(weak.lock() && weak.lock()->answer("x").get() == 11);

        const auto scheduled = doorbell->schedule(Shift{"door", weak, weak});
        CHECK(scheduled.name == "door!" && scheduled.target.lock()->answer("").get() == 10 && scheduled.backup.has_value());

        auto guest = doorbell->invite(20);
        const WeakRef<Housemate> weakGuest(guest);
        const auto gone = WeakRef<Housemate>(doorbell->invite(30));
        const auto gathered = doorbell->gather({weak, gone, weakGuest});
        CHECK(gathered.size() == 2 && gathered[0].lock()->answer("").get() == 10 && gathered[1].lock()->answer("").get() == 20);

        const auto rooms = doorbell->rooms({{"attic", weak}, {"garden", weakGuest}});
        CHECK(rooms.size() == 2 && rooms.at("garden").lock()->answer("").get() == 20);
        const auto found = doorbell->find("garden");
        CHECK(found.isSuccess() && found.value().lock()->answer("ab").get() == 22);
        CHECK(!doorbell->find("cellar").isSuccess() && doorbell->find("cellar").error() == Absence::Away);
        guest.reset();
        CHECK(!gathered[1].lock() && doorbell->gather({weakGuest}).empty());
        CHECK(!rooms.at("garden").lock() && !found.value().lock() && doorbell->find("garden").error() == Absence::Away);

        const auto knocked = doorbell->knock(weak).get();
        const auto sought = doorbell->seek("attic").get();
        CHECK(sought.isSuccess() && sought.value().lock()->answer("abc").get() == 13 && doorbell->seek("cellar").get().error() == Absence::Away);
        const auto planned = doorbell->plan(Shift{"porch", weak, std::nullopt}).get();
        CHECK(knocked.lock()->answer("a").get() == 11 && planned.name == "porch?" && planned.target.lock() && !planned.backup.has_value());

        std::vector<WeakRef<Housemate>> visitors;
        auto visiting = doorbell->visitors().subscribe();

        while (auto visitor = visiting.next()) {
            visitors.push_back(std::move(*visitor));
        }

        auto shifts = doorbell->shifts().subscribe();
        const auto night = shifts.next();
        CHECK(visitors.size() == 2 && visitors[1].lock()->answer("").get() == 10 && night && night->name == "night" && night->backup->lock() && !shifts.next());

        const auto current = doorbell->current();
        housemate.reset();

        // The doorbell, the returned weak references and the record copies never kept the housemate alive.
        CHECK(doorbell->ring("abc") == -1);
        CHECK(!weak.lock() && !current.lock() && !scheduled.target.lock() && !scheduled.backup->lock() && !gathered[0].lock() && !knocked.lock() && !sought.value().lock() && !planned.target.lock() && !visitors[0].lock() && !night->target.lock());
        verifyRejections();
        polyglue::ServiceRegistry::clear<Doorbell>();
    }

   private:
    static void verifyRejections() {
        try {
            const WeakRef<Housemate> empty(std::shared_ptr<Housemate>{});
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }

        const auto doorbell = polyglue::ServiceRegistry::get<Doorbell>();

        try {
            doorbell->remember(WeakRef<Housemate>());
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }
    }
};

}  // namespace app::doorbell::check

int main() {
    app::doorbell::check::DoorbellChecks::verify();
}
