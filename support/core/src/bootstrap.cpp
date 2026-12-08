#include <polyglue/bootstrap.h>

namespace polyglue {

// The table this core hands to the libraries that borrow it. It never changes, so it needs no lease.
class Bootstrap {
   public:
#define POLYGLUE_ENTRY_STATUS(function, member, parameters, arguments) function,
#define POLYGLUE_ENTRY_VALUE(result, function, member, parameters, arguments) function,
#define POLYGLUE_ENTRY_VOID(function, member, parameters, arguments) function,
    static constexpr polyglue_bootstrap_table table{{POLYGLUE_ABI_VERSION, sizeof(polyglue_bootstrap_table)}, POLYGLUE_BOOTSTRAP_FUNCTIONS(POLYGLUE_ENTRY_STATUS, POLYGLUE_ENTRY_VALUE, POLYGLUE_ENTRY_VOID)};
#undef POLYGLUE_ENTRY_STATUS
#undef POLYGLUE_ENTRY_VALUE
#undef POLYGLUE_ENTRY_VOID
};

}  // namespace polyglue

extern "C" polyglue_status POLYGLUE_CALL polyglue_bootstrap(uint32_t abiVersion, const polyglue_bootstrap_table** table) {
    if (table == nullptr) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    *table = nullptr;

    if (abiVersion != POLYGLUE_ABI_VERSION) {
        return POLYGLUE_INCOMPATIBLE_ABI;
    }

    *table = &polyglue::Bootstrap::table;
    return POLYGLUE_OK;
}

// A core owns its implementation, so it never forwards through the table of another core.
extern "C" polyglue_status POLYGLUE_CALL polyglue_borrow(const polyglue_bootstrap_table*) {
    return POLYGLUE_INVALID_STATE;
}
