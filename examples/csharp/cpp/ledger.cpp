#include "cpp-bank.hpp"
#include "cpp-ledger.hpp"

#include <memory>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

std::shared_ptr<app::ledger::Ledger> app::ledger::Ledger::create(std::string holder) {
    return std::make_shared<CppLedger>(std::move(holder));
}

void app::ledger::Setup::install() {
    polyglue::ServiceRegistry::set<Bank>(std::make_shared<CppBank>());
}
