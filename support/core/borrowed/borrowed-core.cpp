#include <polyglue/bootstrap.h>

#include <atomic>

namespace polyglue {

// The table of the core that owns the process. A borrowed build has no core of its own, so every C ABI function forwards through this table.
class BorrowedCore {
   public:
    static const polyglue_bootstrap_table* table() noexcept {
        return storedTable.load(std::memory_order_acquire);
    }

    static polyglue_status borrow(const polyglue_bootstrap_table* table) noexcept {
        if (table == nullptr) {
            return POLYGLUE_INVALID_ARGUMENT;
        }

        if (table->header.abiVersion != POLYGLUE_ABI_VERSION || table->header.structSize != sizeof(polyglue_bootstrap_table)) {
            return POLYGLUE_INCOMPATIBLE_ABI;
        }

        const polyglue_bootstrap_table* expected = nullptr;
        const auto stored = storedTable.compare_exchange_strong(expected, table, std::memory_order_acq_rel);
        return stored || expected == table ? POLYGLUE_OK : POLYGLUE_INVALID_STATE;
    }

    // The result of a call made before any table, so a value-returning function never reads a missing core.
    template <typename Result>
    static Result missing() noexcept {
        return Result{};
    }

   private:
    static inline std::atomic<const polyglue_bootstrap_table*> storedTable{nullptr};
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

    return POLYGLUE_INVALID_STATE;
}

// clang-format off
#define POLYGLUE_FORWARD_STATUS(function, member, parameters, arguments) \
    extern "C" polyglue_status POLYGLUE_CALL function parameters { \
        const auto* table = polyglue::BorrowedCore::table(); \
        return table == nullptr ? POLYGLUE_INVALID_STATE : table->member arguments; \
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

POLYGLUE_BOOTSTRAP_FUNCTIONS(POLYGLUE_FORWARD_STATUS, POLYGLUE_FORWARD_VALUE, POLYGLUE_FORWARD_VOID)
