#ifndef VAULT_CPP_VAULT_HPP
#define VAULT_CPP_VAULT_HPP

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vault/Audit.hpp>
#include <vault/Entry.hpp>
#include <vault/Kind.hpp>
#include <vault/Office.hpp>
#include <vault/Refusal.hpp>
#include <vault/Vault.hpp>
#include <vector>

namespace vault::sample {

// Every operation allocates its result, so a failed allocation can land inside the implementation as well as in the generated bridge around it.
class CppVault final : public Vault {
   public:
    // The vaults that live, so a sweep that does not count C++ allocations still finds a reference nobody released.
    static inline std::atomic<long> live{0};

    explicit CppVault(std::string name) : storedName(std::move(name)) {
        live.fetch_add(1, std::memory_order_relaxed);
    }

    ~CppVault() override {
        live.fetch_sub(1, std::memory_order_relaxed);
    }

    CppVault(const CppVault&) = delete;
    CppVault& operator=(const CppVault&) = delete;

    Entry store(Entry entry) override {
        entry.label = storedName + ": " + entry.label;
        entry.tags.push_back("kept");
        return entry;
    }

    std::vector<std::string> labels(std::string prefix) override {
        return {prefix + "rent", prefix + "food"};
    }

    std::map<std::string, int64_t> totals(std::vector<Entry> entries) override {
        std::map<std::string, int64_t> sums;

        for (const auto& entry : entries) {
            sums[entry.label] += entry.cents;
        }

        return sums;
    }

    std::optional<Entry> find(std::optional<std::string> label) override {
        if (!label || *label != "rent") {
            return std::nullopt;
        }

        return Entry{"rent", 1200, Kind::Withdrawal, {1, 2, 3}, {"home"}, "monthly"};
    }

    polyglue::Result<int64_t, Refusal> withdraw(int64_t cents) override {
        if (cents > 100) {
            return polyglue::Result<int64_t, Refusal>::failure(Refusal::Overdrawn);
        }

        return polyglue::Result<int64_t, Refusal>::success(100 - cents);
    }

    std::string review(Audit audit) override {
        return audit(Entry{"coffee", 450, Kind::Withdrawal, {9}, {"cafe", "morning"}, std::nullopt});
    }

    std::shared_ptr<Vault> branch(std::string name) override {
        return std::make_shared<CppVault>(storedName + "/" + name);
    }

    std::map<std::string, Office> offices(std::vector<std::string> names) override {
        std::map<std::string, Office> kept;

        for (const auto& name : names) {
            kept.emplace(name, Office{name, {branch(name + "/front"), branch(name + "/back")}});
        }

        return kept;
    }

   private:
    std::string storedName;
};

}  // namespace vault::sample

#endif
