#ifndef ACCOUNTS_CPP_ACCOUNTS_HPP
#define ACCOUNTS_CPP_ACCOUNTS_HPP

#include <app/accounts/accounts.hpp>
#include <cstdint>
#include <memory>
#include <optional>
#include <polyglue/weak-ref.hpp>
#include <string>
#include <vector>

#include "cpp-audit-clock.hpp"
#include "cpp-clock.hpp"
#include "cpp-countdown-timer.hpp"

namespace app::accounts {

// The accounts use the user, role and clock types of the domain module.
class CppAccounts final : public Accounts {
   public:
    domain::User find(uint64_t id) override {
        return domain::User{id, "user " + std::to_string(id)};
    }

    // A long name earns the admin role, so the role comes back from the account C++ received.
    domain::Role save(Account account) override {
        return account.owner.name.size() > 4 ? domain::Role::Admin : account.role;
    }

    int64_t stamp(std::shared_ptr<domain::Clock> clock) override {
        return clock->now() * 10;
    }

    std::shared_ptr<domain::Clock> clock() override {
        return storedClock;
    }

    domain::Tally<int32_t> visit(domain::Tally<int32_t> score) override {
        return {score.value, score.visits + 1};
    }

    domain::Tally<Account> recount(domain::Tally<Account> tally) override {
        return {tally.value, tally.visits + 1};
    }

    domain::Tally<std::shared_ptr<domain::Clock>> relay(domain::Tally<std::shared_ptr<domain::Clock>> tally) override {
        return {tally.value, tally.visits + 1};
    }

    domain::Tally<polyglue::DataRef> seal(domain::Tally<polyglue::DataRef> tally) override {
        return {tally.value, tally.visits + 1};
    }

    domain::Tally<std::optional<Account>> latest(domain::Tally<std::vector<Account>> history) override {
        if (history.value.empty()) {
            return {std::nullopt, history.visits};
        }

        return {history.value.back(), history.visits};
    }

    std::shared_ptr<AuditClock> auditClock() override {
        return std::make_shared<CppAuditClock>();
    }

    // A clock of the domain module casts to the audit clock of this module only when its provider advertises it.
    int64_t driftOf(std::shared_ptr<domain::Clock> clock) override {
        const auto auditClock = AuditClock::cast(clock);
        return auditClock ? auditClock->drift() : -1;
    }

    std::shared_ptr<domain::Clock> resend(std::shared_ptr<domain::Clock> clock) override {
        return clock;
    }

    std::shared_ptr<domain::Timer> timer() override {
        return std::make_shared<CppCountdownTimer>();
    }

    std::shared_ptr<AuditLedger> keep(std::shared_ptr<AuditLedger> ledger) override {
        return ledger;
    }

    int64_t inspect(std::optional<domain::Notice> notice, polyglue::WeakRef<domain::Clock> clock) override {
        const auto locked = clock.lock();
        return locked ? locked->now() + (notice ? (*notice)(5) : 0) : -1;
    }

   private:
    std::shared_ptr<domain::Clock> storedClock = std::make_shared<CppClock>();
};

}  // namespace app::accounts

#endif
