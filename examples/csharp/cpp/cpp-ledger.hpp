#ifndef LEDGER_CPP_LEDGER_HPP
#define LEDGER_CPP_LEDGER_HPP

#include <cstdint>
#include <ledger/Accountant.hpp>
#include <ledger/Amount.hpp>
#include <ledger/Clock.hpp>
#include <ledger/Entry.hpp>
#include <ledger/Kind.hpp>
#include <ledger/Ledger.hpp>
#include <memory>
#include <mutex>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <utility>
#include <vector>

namespace app::ledger {

// A ledger kept in C++. C# creates it with Ledger.Create and never implements it.
class CppLedger final : public Ledger {
   public:
    explicit CppLedger(std::string holder) : storedHolder(std::move(holder)) {}

    std::string owner() override {
        return storedHolder;
    }

    int32_t add(Entry entry) override {
        if (entry.title.empty()) {
            throw polyglue::RuntimeError(polyglue::Status::InvalidArgument);
        }

        const std::lock_guard lock(storedMutex);
        storedEntries.push_back(std::move(entry));
        return static_cast<int32_t>(storedEntries.size());
    }

    Amount total() override {
        const std::lock_guard lock(storedMutex);
        int64_t cents = 0;

        for (const auto& entry : storedEntries) {
            cents += entry.kind == Kind::Expense ? -entry.amount.cents : entry.amount.cents;
        }

        return Amount{cents, "BRL"};
    }

    std::optional<Entry> find(std::string title) override {
        const std::lock_guard lock(storedMutex);

        for (const auto& entry : storedEntries) {
            if (entry.title == title) {
                return entry;
            }
        }

        return std::nullopt;
    }

    // Calls the C# accountant once for every entry with the title, outside the lock.
    int32_t watch(std::shared_ptr<Accountant> accountant, std::string title) override {
        const auto matches = matching(title);

        for (const auto& entry : matches) {
            accountant->onEntry(entry);
        }

        return static_cast<int32_t>(matches.size());
    }

    // Reads the time through the clock C# set in its service slot.
    int64_t checkClock() override {
        return polyglue::ServiceRegistry::get<Clock>()->now();
    }

   private:
    std::vector<Entry> matching(const std::string& title) {
        const std::lock_guard lock(storedMutex);
        std::vector<Entry> matches;

        for (const auto& entry : storedEntries) {
            if (entry.title == title) {
                matches.push_back(entry);
            }
        }

        return matches;
    }

    std::string storedHolder;
    std::mutex storedMutex;
    std::vector<Entry> storedEntries;
};

}  // namespace app::ledger

#endif
