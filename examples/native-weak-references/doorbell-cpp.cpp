#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>

#include "doorbell.hpp"

#include <polyglue/service-registry.hpp>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using app::doorbell::Doorbell;
using app::doorbell::Housemate;
using app::doorbell::Shift;
using polyglue::WeakRef;

namespace app::doorbell::check {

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
class WeakDoorbell final : public Doorbell {
   public:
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

   private:
    WeakRef<Housemate> storedHousemate;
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

        const auto current = doorbell->current();
        housemate.reset();

        // The doorbell, the returned weak references and the record copies never kept the housemate alive.
        CHECK(doorbell->ring("abc") == -1);
        CHECK(!weak.lock() && !current.lock() && !scheduled.target.lock() && !scheduled.backup->lock());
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
