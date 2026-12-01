#include "cpp-ledger.hpp"

#include <limits>

std::set<std::string> objc_ledger::fixture::CppLedger::tags(std::set<std::string> values) {
    values.insert("seen");
    return values;
}

std::set<bool> objc_ledger::fixture::CppLedger::switches(std::set<bool> values) {
    std::set<bool> flipped;

    for (const bool value : values) {
        flipped.insert(!value);
    }

    return flipped;
}

std::set<uint64_t> objc_ledger::fixture::CppLedger::wide(std::set<uint64_t> values) {
    values.insert(std::numeric_limits<uint64_t>::max());
    return values;
}

std::set<objc_ledger::Tier> objc_ledger::fixture::CppLedger::tiers(std::set<Tier> values) {
    std::set<Tier> missing;

    for (const Tier tier : {Tier::Basic, Tier::Gold}) {
        if (!values.contains(tier)) {
            missing.insert(tier);
        }
    }

    return missing;
}

std::map<std::string, int64_t> objc_ledger::fixture::CppLedger::totals(std::map<std::string, int64_t> values) {
    int64_t sum = 0;

    for (auto& [name, amount] : values) {
        sum += amount;
        amount *= 2;
    }

    values["total"] = sum;
    return values;
}

std::map<int32_t, std::set<std::string>> objc_ledger::fixture::CppLedger::groups(std::map<int32_t, std::set<std::string>> values) {
    std::map<int32_t, std::set<std::string>> moved;

    for (auto& [key, names] : values) {
        names.insert("x");
        moved.emplace(key + 1, std::move(names));
    }

    return moved;
}

std::map<std::string, objc_ledger::Account> objc_ledger::fixture::CppLedger::accounts(std::map<std::string, Account> values) {
    for (auto& [name, account] : values) {
        account.number += 1;
    }

    return values;
}

objc_ledger::Account objc_ledger::fixture::CppLedger::update(Account account) {
    account.tags.insert("updated");
    account.limits[Tier::Gold] = account.limits[Tier::Basic] * 2;

    if (account.notes) {
        account.notes->emplace("seen", std::nullopt);
    } else {
        account.notes = std::map<std::string, std::optional<int32_t>>{{"fresh", 1}};
    }

    return account;
}

std::string objc_ledger::fixture::CppLedger::find(int64_t number) {
    return "#" + std::to_string(number);
}

int64_t objc_ledger::fixture::CppLedger::find(std::string name) {
    return static_cast<int64_t>(name.size());
}

std::string objc_ledger::fixture::CppLedger::describe(Error error, FieldValue field, PolyGlueValue value) {
    return error.message + "/" + field.name + "/" + std::to_string(value.amount + error.code);
}

int64_t objc_ledger::fixture::CppLedger::audit(std::shared_ptr<Auditor> auditor, std::map<std::string, int64_t> totals) {
    return auditor->review(std::move(totals), {Tier::Basic, Tier::Gold}) + 1;
}
