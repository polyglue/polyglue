#include "cpp-ledger.hpp"

#include <memory>

std::shared_ptr<objc_ledger::Ledger> objc_ledger::Ledger::create() {
    return std::make_shared<fixture::CppLedger>();
}
