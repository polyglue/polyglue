#ifndef VAULT_CPP_VAULT_HPP
#define VAULT_CPP_VAULT_HPP

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "vault.hpp"

namespace vault::sample {

// Every operation allocates its result, so a failed allocation can land inside the implementation as well as in the generated glue around it.
class CppVault final : public Vault {
   public:
    explicit CppVault(std::string name) : storedName(std::move(name)) {}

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

   private:
    std::string storedName;
};

}  // namespace vault::sample

#endif
