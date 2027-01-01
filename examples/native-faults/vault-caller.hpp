#ifndef VAULT_VAULT_CALLER_HPP
#define VAULT_VAULT_CALLER_HPP

#include <polyglue/service.h>
#include <polyglue/value.h>
#include <vault/audit.h>
#include <vault/entry.h>
#include <vault/kind.h>
#include <vault/office.h>
#include <vault/refusal.h>
#include <vault/vault.h>

#include <cstdint>
#include <polyglue/runtime-error.hpp>
#include <string_view>

namespace vault::sample {

// Calls the vault service through its C functions, so every argument and every result is converted at the C ABI. A failed call throws its status, and each method answers whether the result is exact.
class VaultCaller {
   public:
    VaultCaller() { require(polyglue_service_get(polyglue_service("vault.Vault"), &storedVault, nullptr)); }
    explicit VaultCaller(polyglue::abi::Token vault) noexcept : storedVault(vault) {}
    ~VaultCaller() { polyglue_provider_clear(&storedVault); }

    VaultCaller(const VaultCaller&) = delete;
    VaultCaller& operator=(const VaultCaller&) = delete;

    bool stores() const { return stores("main: rent"); }

    bool lists() const {
        Owner owner;
        polyglue::abi::List labels{};
        require(vault_labels(storedVault, polyglue_text("home "), &labels, &owner.token, nullptr));
        const auto* items = static_cast<const polyglue::abi::BytesView*>(labels.items);
        return labels.count == 2 && text(items[0]) == "home rent" && text(items[1]) == "home food";
    }

    bool sums() const {
        const vault_entry entries[] = {rent(), rent()};
        Owner owner;
        polyglue::abi::Map totals{};
        require(vault_totals(storedVault, {entries, 2}, &totals, &owner.token, nullptr));
        return totals.count == 1 && text(*static_cast<const polyglue::abi::BytesView*>(totals.keys)) == "rent" && *static_cast<const std::int64_t*>(totals.values) == 2400;
    }

    bool finds() const {
        const auto label = polyglue_text("rent");
        Owner owner;
        Owner missingOwner;
        const vault_entry* found = nullptr;
        const vault_entry* missing = &unread;
        require(vault_find(storedVault, &label, &found, &owner.token, nullptr));
        require(vault_find(storedVault, nullptr, &missing, &missingOwner.token, nullptr));
        return found != nullptr && found->memo != nullptr && text(*found->memo) == "monthly" && missing == nullptr;
    }

    bool withdraws() const {
        Owner owner;
        Owner refusedOwner;
        polyglue::abi::Result allowed{};
        polyglue::abi::Result refused{};
        require(vault_withdraw(storedVault, 40, &allowed, &owner.token, nullptr));
        require(vault_withdraw(storedVault, 400, &refused, &refusedOwner.token, nullptr));
        return allowed.failed == 0 && *static_cast<const std::int64_t*>(allowed.value) == 60 && refused.failed == 1 && *static_cast<const vault_refusal*>(refused.value) == VAULT_REFUSAL_OVERDRAWN;
    }

    bool reviews() const {
        polyglue::abi::Token callback{};
        require(vault_audit_implement(VaultCaller::audit, nullptr, nullptr, nullptr, &callback, nullptr));
        const VaultCaller held(callback);
        Owner owner;
        polyglue::abi::BytesView line{};
        require(vault_review(storedVault, callback, &line, &owner.token, nullptr));
        return text(line) == "coffee";
    }

    bool branches() const {
        polyglue::abi::Token branch{};
        require(vault_branch(storedVault, polyglue_text("north"), &branch, nullptr));
        return VaultCaller(branch).stores("main/north: rent");
    }

    bool opensOffices() const {
        const polyglue::abi::BytesView names[] = {polyglue_text("east"), polyglue_text("west")};
        Owner owner;
        polyglue::abi::Map offices{};
        require(vault_offices(storedVault, {names, 2}, &offices, &owner.token, nullptr));
        const auto* items = static_cast<const vault_office*>(offices.values);
        return offices.count == 2 && text(items[1].name) == "west" && items[0].vaults.count == 2 && items[1].vaults.count == 2;
    }

   private:
    // The memory a result borrows from.
    struct Owner {
        polyglue::abi::Token token{};

        ~Owner() { polyglue_value_clear(&token); }
    };

    static void require(polyglue::abi::Status status) {
        if (status != polyglue::Status::Ok) {
            throw polyglue::RuntimeError(static_cast<polyglue::Status>(status));
        }
    }

    static std::string_view text(polyglue::abi::BytesView view) noexcept { return {reinterpret_cast<const char*>(view.data), static_cast<std::size_t>(view.size)}; }

    static vault_entry rent() noexcept {
        static constexpr std::uint8_t receipt[] = {0, 255, 128};
        static const polyglue::abi::BytesView tags[] = {polyglue_text("home"), polyglue_text("monthly")};
        static const auto memo = polyglue_text("\xc3\xa9 paid");
        return {polyglue_text("rent"), 1200, VAULT_KIND_WITHDRAWAL, {receipt, 3}, {tags, 2}, &memo};
    }

    // Answers with the label of the entry.
    static polyglue::abi::Status audit(void*, vault_entry entry, polyglue::abi::Reply* reply, polyglue::abi::ErrorDetails** details) noexcept { return polyglue_submit(reply, &entry.label, sizeof(entry.label), details); }

    bool stores(std::string_view label) const {
        Owner owner;
        vault_entry stored{};
        require(vault_store(storedVault, rent(), &stored, &owner.token, nullptr));
        return text(stored.label) == label && text(stored.receipt) == text(rent().receipt) && stored.tags.count == 3 && stored.memo != nullptr && text(*stored.memo) == text(*rent().memo);
    }

    static constexpr vault_entry unread{};

    polyglue::abi::Token storedVault{};
};

}  // namespace vault::sample

#endif
