#ifndef CONFORMANCE_PAIRS_CPP_OBJECT_CONSUMER_HPP
#define CONFORMANCE_PAIRS_CPP_OBJECT_CONSUMER_HPP

#include <memory>
#include <string>
#include <thread>
#include <utility>

#include "cpp-counter.hpp"
#include "cpp-named-counter.hpp"
#include "cpp-recorder.hpp"
#include "pairs.hpp"

namespace conformance::pairs {

// Exchanges objects and callbacks with a partner from C++ and records each passed case.
class CppObjectConsumer {
   public:
    CppObjectConsumer(std::shared_ptr<ObjectPartner> partner, std::string provider) : storedPartner(std::move(partner)), storedRecorder(std::move(provider)) {}

    void verify() const {
        verifyOwnObjects();
        verifyCreatedObjects();
        verifyInheritance();
        verifyCallbacks();
    }

   private:
    // The caller implements these counters and the partner uses them. A C++ object returns as the same pointer.
    void verifyOwnObjects() const {
        const auto own = std::make_shared<CppCounter>("till", 5);
        const auto other = std::make_shared<CppCounter>("door", 50);
        requireInput(storedPartner->useCounter(own, 2) == "till:7", "both-directions");
        requireInput(own->total() == 7 && other->total() == 50, "identity");
        const auto echoed = storedPartner->echoCounter(own);
        requireRoundTrip(echoed == own && echoed->add(3) == 10 && own->total() == 10 && other->total() == 50, "identity");
    }

    // The partner implements these counters and the caller uses them.
    void verifyCreatedObjects() const {
        const auto first = storedPartner->createCounter("one", 1);
        const auto second = storedPartner->createCounter("two", 100);
        requireInput(first->label() == "one" && second->label() == "two", "factory");
        requireInput(first->add(1) == 2 && second->add(1) == 101 && first->add(1) == 3, "multiple-objects");
        requireRoundTrip(storedPartner->echoCounter(first)->add(1) == 4 && first->add(1) == 5, "factory");
        requireRoundTrip(storedPartner->echoCounter(second)->add(1) == 102 && first->add(1) == 6, "multiple-objects");
        requireRoundTrip(storedPartner->useCounter(first, 4) == "one:10" && first->add(1) == 11, "both-directions");
    }

    // A derived counter returns as its base, and a cast finds the derived interface again.
    void verifyInheritance() const {
        const auto own = std::make_shared<CppNamedCounter>("desk", "Ana");
        requireInput(storedPartner->useNamed(own, 4) == "desk:Ana:4" && own->add(1) == 5, "inheritance");
        const auto created = storedPartner->createNamed("safe", "Bia");
        const auto echoed = storedPartner->echoNamed(created);
        const auto named = NamedCounter::cast(echoed);
        const auto plain = NamedCounter::cast(storedPartner->createCounter("one", 1));
        requireRoundTrip(echoed->add(6) == 6 && created->add(1) == 7 && named && named->owner() == "Bia" && !plain, "inheritance");
    }

    void verifyCallbacks() const {
        int calls = 0;
        std::thread::id thread;
        // clang-format off
        const Step step = [&](int32_t value) {
            ++calls;
            thread = std::this_thread::get_id();
            return value + 10;
        };
        // clang-format on
        requireCallback(storedPartner->callScoped(step) == 36 && calls == 3 && storedPartner->refusesLateStep() && calls == 3, "scoped");
        storedPartner->keep(step);
        const bool kept = storedPartner->callKept(7) == 17 && calls == 4;
        storedPartner->forget();
        const auto forgotten = CppRecorder::failure([this] { storedPartner->callKept(7); });
        requireCallback(kept && forgotten != polyglue::Status::Ok && calls == 4, "retained");
        requireCallback(storedPartner->callOnce(step, 1) && calls == 5, "one-shot");
        requireCallback(storedPartner->callFromThread(step, 8) == 18 && calls == 6 && thread != std::this_thread::get_id(), "thread-affinity");
        const Step created = storedPartner->createStep(20);
        requireCallback(created(2) == 22 && storedPartner->callScoped(created) == 66, "return-values");
    }

    void requireInput(bool condition, const std::string& name) const {
        storedRecorder.require(condition, "interfaces.interface." + name, "input-output");
    }

    void requireRoundTrip(bool condition, const std::string& name) const {
        storedRecorder.require(condition, "interfaces.interface." + name, "round-trip");
    }

    void requireCallback(bool condition, const std::string& name) const {
        storedRecorder.require(condition, "callbacks.callback." + name, "callback-and-stream");
    }

    std::shared_ptr<ObjectPartner> storedPartner;
    CppRecorder storedRecorder;
};

}  // namespace conformance::pairs

#endif
