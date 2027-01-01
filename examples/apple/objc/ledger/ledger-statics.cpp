#include "cpp-ledger.hpp"

#include <memory>

std::shared_ptr<ledger::Ledger> ledger::Ledger::create() {
    return std::make_shared<fixture::CppLedger>();
}
