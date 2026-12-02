#include "cpp-bank.hpp"
#include "cpp-ledger.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

std::shared_ptr<app::ledger::Ledger> app::ledger::Ledger::create(std::string holder) {
    return std::make_shared<CppLedger>(std::move(holder));
}

std::shared_ptr<app::ledger::Bank> app::ledger::Bank::create() {
    return Bank::wrap(std::make_shared<CppBank>());
}

std::shared_ptr<app::ledger::Bank> app::ledger::Bank::shared() {
    static const auto instance = Bank::wrap(std::make_shared<CppBank>());
    return instance;
}

int32_t app::ledger::Bank::opened() {
    return CppBank::opened();
}

void app::ledger::Setup::install() {
    polyglue::ServiceRegistry::set<Bank>(std::make_shared<CppBank>());
}
