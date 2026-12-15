#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <polyglue/service-registry.hpp>
#include <utility>

#include "cpp-foreman.hpp"
#include "cpp-night-shift.hpp"
#include "crew.hpp"

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

using app::crew::Boss;
using app::crew::Crew;
using app::crew::Foreman;
using app::crew::NightShift;
using app::crew::Shift;
using app::crew::Worker;
using polyglue::Completion;

namespace app::crew::check {

// A local worker counts its calls, so a check can prove that every reference reaches this same provider.
class CountingWorker final : public Worker::Provider {
   public:
    void run(int32_t n, Completion<int32_t> completion) override {
        ++storedCalls;
        CHECK(completion.complete(n * 2) == polyglue::Status::Ok);
    }

    int32_t calls() override {
        return storedCalls;
    }

   private:
    std::atomic<int32_t> storedCalls{0};
};

// The boss hands out workers, passes references back and promotes them asynchronously.
class CppBoss final : public Boss::Provider {
   public:
    std::shared_ptr<Worker> pick() override {
        return Worker::wrap(std::make_shared<CountingWorker>());
    }

    std::shared_ptr<Worker> pass(std::shared_ptr<Worker> worker) override {
        return worker;
    }

    Crew crew(std::shared_ptr<Worker> worker) override {
        return Crew{worker, worker};
    }

    void promote(std::shared_ptr<Worker> worker, Completion<std::shared_ptr<Worker>> completion) override {
        CHECK(completion.complete(std::move(worker)) == polyglue::Status::Ok);
    }
};

class CrewChecks {
   public:
    static void verify() {
        polyglue::ServiceRegistry::set<Boss>(std::make_shared<CppBoss>());
        const auto boss = polyglue::ServiceRegistry::get<Boss>();

        const auto picked = boss->pick();
        CHECK(picked->run(2).get() == 4);
        CHECK(picked->calls() == 1);

        const auto local = std::make_shared<CountingWorker>();
        const auto reference = Worker::wrap(local);
        const auto passed = boss->pass(reference);
        CHECK(passed->run(3).get() == 6);
        CHECK(local->calls() == 1);

        const auto crew = boss->crew(reference);
        CHECK(crew.lead->run(4).get() == 8 && crew.spare.has_value() && (*crew.spare)->calls() == 2);

        const auto promoted = boss->promote(reference).get();
        CHECK(promoted->run(5).get() == 10);
        CHECK(local->calls() == 3);

        verifyRejections();
        polyglue::ServiceRegistry::clear<Boss>();
        verifyInheritance();
    }

   private:
    // A derived interface reaches the async operations it inherits through the base view of its provider, and a provider stored as a base binds as its most derived interface.
    static void verifyInheritance() {
        const auto foreman = Foreman::wrap(std::make_shared<CppForeman>());
        CHECK(foreman->run(2).get() == 6 && foreman->plan(3).get() == "3 days" && foreman->crewSize() == 6);

        const std::shared_ptr<Worker> worker = foreman;
        CHECK(worker->run(4).get() == 12 && Foreman::cast(worker) == foreman);
        CHECK(Foreman::cast(Worker::wrap(std::make_shared<CountingWorker>())) == nullptr);

        polyglue::ServiceRegistry::set<Worker>(std::make_shared<CppForeman>());
        const auto stored = Foreman::cast(polyglue::ServiceRegistry::get<Worker>());
        CHECK(stored && stored->plan(1).get() == "1 days" && stored->run(1).get() == 3);
        polyglue::ServiceRegistry::clear<Worker>();

        // An async interface may inherit a synchronous one, and a night shift stored in the shift slot still casts down.
        const auto nightShift = NightShift::wrap(std::make_shared<CppNightShift>());
        CHECK(nightShift->hours() == 8 && nightShift->clockIn().get() == "22:00");

        polyglue::ServiceRegistry::set<Shift>(std::make_shared<CppNightShift>());
        const auto shift = polyglue::ServiceRegistry::get<Shift>();
        const auto storedShift = NightShift::cast(shift);
        CHECK(shift->hours() == 8 && storedShift && storedShift->clockIn().get() == "22:00");
        polyglue::ServiceRegistry::clear<Shift>();
    }

    static void verifyRejections() {
        try {
            (void)Worker::wrap(nullptr);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }
    }
};

}  // namespace app::crew::check

int main() {
    app::crew::check::CrewChecks::verify();
}
