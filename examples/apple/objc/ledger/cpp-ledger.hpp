#pragma once

#include <ledger/Account.hpp>
#include <ledger/Auditor.hpp>
#include <ledger/Error.hpp>
#include <ledger/FieldValue.hpp>
#include <ledger/Ledger.hpp>
#include <ledger/PolyGlueValue.hpp>
#include <ledger/Tier.hpp>

namespace ledger::fixture {

// The C++ ledger that Objective-C creates through Ledger.create().
class CppLedger final : public Ledger {
   public:
    std::set<std::string> tags(std::set<std::string> values) override;
    std::set<bool> switches(std::set<bool> values) override;
    std::set<uint64_t> wide(std::set<uint64_t> values) override;
    std::set<Tier> tiers(std::set<Tier> values) override;
    std::map<std::string, int64_t> totals(std::map<std::string, int64_t> values) override;
    std::map<int32_t, std::set<std::string>> groups(std::map<int32_t, std::set<std::string>> values) override;
    std::map<std::string, Account> accounts(std::map<std::string, Account> values) override;
    Account update(Account account) override;
    std::string find(int64_t number) override;
    int64_t find(std::string name) override;
    std::string describe(Error error, FieldValue field, PolyGlueValue value) override;
    int64_t audit(std::shared_ptr<Auditor> auditor, std::map<std::string, int64_t> totals) override;
};

}  // namespace ledger::fixture
