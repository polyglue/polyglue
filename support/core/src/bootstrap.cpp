#include <polyglue/abi-layout.h>
#include <polyglue/bootstrap.h>

#include "library-lease.hpp"

namespace polyglue {

// The table this core hands to the libraries that borrow it. It never changes, and the core stays loaded once it hands the table out.
class Bootstrap {
   public:
#define POLYGLUE_ENTRY_STATUS(function, member, parameters, arguments) function,
#define POLYGLUE_ENTRY_DIRECT(function, member, parameters, arguments) function,
#define POLYGLUE_ENTRY_VALUE(result, function, member, parameters, arguments) function,
#define POLYGLUE_ENTRY_VOID(function, member, parameters, arguments) function,
    static constexpr abi::BootstrapTable table{{abi::abiVersion, sizeof(abi::BootstrapTable)}, POLYGLUE_BOOTSTRAP_FUNCTIONS(POLYGLUE_ENTRY_STATUS, POLYGLUE_ENTRY_DIRECT, POLYGLUE_ENTRY_VALUE, POLYGLUE_ENTRY_VOID)};
#undef POLYGLUE_ENTRY_STATUS
#undef POLYGLUE_ENTRY_DIRECT
#undef POLYGLUE_ENTRY_VALUE
#undef POLYGLUE_ENTRY_VOID
};

}  // namespace polyglue

extern "C" polyglue_status POLYGLUE_CALL polyglue_bootstrap(uint32_t abiVersion, const polyglue_bootstrap_table** table) {
    if (table == nullptr) {
        return polyglue::Status::InvalidArgument;
    }

    *table = nullptr;

    if (abiVersion != polyglue::abi::abiVersion) {
        return polyglue::Status::IncompatibleAbi;
    }

    const auto kept = polyglue::LibraryLease::keepCore();

    if (kept != polyglue::Status::Ok) {
        return kept;
    }

    *table = &polyglue::Bootstrap::table;
    return polyglue::Status::Ok;
}

// A core owns its implementation, so it never forwards through the table of another core.
extern "C" polyglue_status POLYGLUE_CALL polyglue_borrow(const polyglue_bootstrap_table*) {
    return polyglue::Status::InvalidState;
}
