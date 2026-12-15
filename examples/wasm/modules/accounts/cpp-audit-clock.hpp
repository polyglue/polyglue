#ifndef ACCOUNTS_CPP_AUDIT_CLOCK_HPP
#define ACCOUNTS_CPP_AUDIT_CLOCK_HPP

#include <app/accounts/accounts.hpp>
#include <cstdint>

namespace app::accounts {

// An audit clock only C++ makes. It inherits the domain clock, so JavaScript receives it as a clock and casts it back.
class CppAuditClock final : public AuditClock {
   public:
    int64_t now() override { return 500; }
    int64_t drift() override { return 7; }
};

}  // namespace app::accounts

#endif
