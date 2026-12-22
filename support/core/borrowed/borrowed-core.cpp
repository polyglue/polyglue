#include <polyglue/abi-layout.h>
#include <polyglue/bootstrap.h>

#include <atomic>

namespace polyglue {

// The table of the core that owns the process. A borrowed build has no core of its own, so every C ABI function forwards through this table.
class BorrowedCore {
   public:
    static const abi::BootstrapTable* table() noexcept {
        return storedTable.load(std::memory_order_acquire);
    }

    static Status borrow(const abi::BootstrapTable* table) noexcept {
        if (table == nullptr) {
            return Status::InvalidArgument;
        }

        if (table->header.abiVersion != abi::abiVersion || table->header.structSize != sizeof(abi::BootstrapTable)) {
            return Status::IncompatibleAbi;
        }

        const abi::BootstrapTable* expected = nullptr;
        const auto stored = storedTable.compare_exchange_strong(expected, table, std::memory_order_acq_rel);
        return stored || expected == table ? Status::Ok : Status::InvalidState;
    }

    // The result of a call made before any table, so a value-returning function never reads a missing core.
    template <typename Result>
    static Result missing() noexcept {
        return Result{};
    }

   private:
    static inline std::atomic<const abi::BootstrapTable*> storedTable{nullptr};
};

}  // namespace polyglue

extern "C" polyglue_status POLYGLUE_CALL polyglue_borrow(const polyglue_bootstrap_table* table) {
    return polyglue::BorrowedCore::borrow(table);
}

// A borrowed build cannot bootstrap other libraries, because it owns no core.
extern "C" polyglue_status POLYGLUE_CALL polyglue_bootstrap(uint32_t, const polyglue_bootstrap_table** table) {
    if (table != nullptr) {
        *table = nullptr;
    }

    return polyglue::Status::InvalidState;
}

// clang-format off
#define POLYGLUE_FORWARD_STATUS(function, member, parameters, arguments) \
    extern "C" polyglue_status POLYGLUE_CALL function POLYGLUE_WITH_DETAILS parameters { \
        const auto* table = polyglue::BorrowedCore::table(); \
        return table == nullptr ? polyglue::Status::InvalidState : table->member POLYGLUE_PASS_DETAILS arguments; \
    }
#define POLYGLUE_FORWARD_DIRECT(function, member, parameters, arguments) \
    extern "C" polyglue_status POLYGLUE_CALL function parameters { \
        const auto* table = polyglue::BorrowedCore::table(); \
        return table == nullptr ? polyglue::Status::InvalidState : table->member arguments; \
    }
#define POLYGLUE_FORWARD_VALUE(result, function, member, parameters, arguments) \
    extern "C" result POLYGLUE_CALL function parameters { \
        const auto* table = polyglue::BorrowedCore::table(); \
        return table == nullptr ? polyglue::BorrowedCore::missing<result>() : table->member arguments; \
    }
#define POLYGLUE_FORWARD_VOID(function, member, parameters, arguments) \
    extern "C" void POLYGLUE_CALL function parameters { \
        const auto* table = polyglue::BorrowedCore::table(); \
        if (table != nullptr) { \
            table->member arguments; \
        } \
    }
// clang-format on

POLYGLUE_BOOTSTRAP_FUNCTIONS(POLYGLUE_FORWARD_STATUS, POLYGLUE_FORWARD_DIRECT, POLYGLUE_FORWARD_VALUE, POLYGLUE_FORWARD_VOID)
