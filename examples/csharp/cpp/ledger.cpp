#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>

#include "cpp-bank.hpp"
#include "cpp-ledger.hpp"

std::shared_ptr<app::ledger::Ledger> app::ledger::Ledger::create(std::string holder) {
    return std::make_shared<CppLedger>(std::move(holder));
}

// C++ reaches the C# teller before C# uses its service, so the first call creates it.
std::string app::ledger::Ledger::greeting(std::string name) {
    return polyglue::ServiceRegistry::get<Teller>()->greet(std::move(name));
}

// The vault's C# constructor throws, so C++ reports the message of the failed creation.
std::string app::ledger::Ledger::vaultFailure() {
    try {
        return polyglue::ServiceRegistry::get<Vault>()->open();
    } catch (const polyglue::RuntimeError& error) {
        return error.details().message();
    }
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
