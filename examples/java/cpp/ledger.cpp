#include <chrono>
#include <polyglue/service-registry.hpp>

#include "cpp-ledger.hpp"
#include "cpp-statistics.hpp"

std::shared_ptr<app::ledger::Ledger> app::ledger::Ledger::create(std::string owner) {
    return std::make_shared<CppLedger>(std::move(owner));
}

std::shared_ptr<app::ledger::Statistics> app::ledger::Statistics::create() {
    return std::make_shared<CppStatistics>();
}

std::int32_t app::ledger::Ledger::alive() {
    return CppLedger::alive();
}

std::shared_ptr<app::ledger::Bank> app::ledger::Bank::create() {
    return Bank::wrap(std::make_shared<CppBank>());
}

std::shared_ptr<app::ledger::Bank> app::ledger::Bank::shared() {
    static const auto instance = Bank::wrap(std::make_shared<CppBank>());
    return instance;
}

std::int32_t app::ledger::Bank::opened() {
    return CppBank::opened();
}

// C++ reaches the Java clock through its service slot and waits for its async answer, which Java completes on its own thread.
std::int32_t app::ledger::Checks::verifyClock() {
    const auto clock = polyglue::ServiceRegistry::get<Clock>();
    const auto now = clock->now();
    const auto later = clock->later(std::chrono::nanoseconds(1500000)).get();
    return later - now == std::chrono::microseconds(1500) ? 1 : 0;
}

// A Java notifier passed as an argument answers C++ directly.
std::int32_t app::ledger::Checks::verifyNotifier(std::shared_ptr<Notifier> notifier) {
    return notifier->deliver("direct") == 6 ? 1 : 0;
}
