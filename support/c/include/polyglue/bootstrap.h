#ifndef POLYGLUE_BOOTSTRAP_H
#define POLYGLUE_BOOTSTRAP_H

#include <polyglue/abi.h>
#include <polyglue/array-capture.h>
#include <polyglue/array.h>
#include <polyglue/async.h>
#include <polyglue/bootstrap-functions.h>
#include <polyglue/cancellation.h>
#include <polyglue/data.h>
#include <polyglue/error-details.h>
#include <polyglue/executor.h>
#include <polyglue/list-capture.h>
#include <polyglue/list.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>
#include <polyglue/value-capture.h>
#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POLYGLUE_TABLE_STATUS(function, member, parameters, arguments) polyglue_status(POLYGLUE_CALL* member) POLYGLUE_WITH_DETAILS parameters;
#define POLYGLUE_TABLE_DIRECT(function, member, parameters, arguments) polyglue_status(POLYGLUE_CALL* member) parameters;
#define POLYGLUE_TABLE_VALUE(result, function, member, parameters, arguments) result(POLYGLUE_CALL* member) parameters;
#define POLYGLUE_TABLE_VOID(function, member, parameters, arguments) void(POLYGLUE_CALL * member) parameters;

// The immutable function table of one core. A library built in the borrowed mode routes every C ABI call through the table of the core that owns the process, so it has no core of its own.
typedef struct polyglue_bootstrap_table {
    polyglue_abi_header header;
    POLYGLUE_BOOTSTRAP_FUNCTIONS(POLYGLUE_TABLE_STATUS, POLYGLUE_TABLE_DIRECT, POLYGLUE_TABLE_VALUE, POLYGLUE_TABLE_VOID)
} polyglue_bootstrap_table;

#undef POLYGLUE_TABLE_STATUS
#undef POLYGLUE_TABLE_DIRECT
#undef POLYGLUE_TABLE_VALUE
#undef POLYGLUE_TABLE_VOID

// The two bootstrap functions return only a status, because a library that has borrowed no core yet cannot read or destroy error details.
// Returns the table of this core when the caller was built for the same ABI version, and INCOMPATIBLE_ABI otherwise.
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_bootstrap(uint32_t abiVersion, const polyglue_bootstrap_table** table);

// In a borrowed build, routes every later C ABI call through the table of the owning core. A second table fails with INVALID_STATE, and a call before the first table fails with INVALID_STATE. A core that owns its implementation always returns INVALID_STATE.
POLYGLUE_API polyglue_status POLYGLUE_CALL polyglue_borrow(const polyglue_bootstrap_table* table);

#ifdef __cplusplus
}

// The C++ names of this header's types and constants.
namespace polyglue::abi {

using BootstrapTable = polyglue_bootstrap_table;

}  // namespace polyglue::abi
#endif

#endif
