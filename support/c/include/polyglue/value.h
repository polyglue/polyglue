#ifndef POLYGLUE_VALUE_H
#define POLYGLUE_VALUE_H

#include <polyglue/abi.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PG_VALUE_BYTES 1u
#define PG_VALUE_UTF8 2u
#define PG_DEFAULT_MAX_VALUE_BYTES UINT64_C(67108864)

typedef uint32_t pg_value_kind;

typedef struct pg_bytes_view {
    const uint8_t* data;
    uint64_t size;
} pg_bytes_view;

typedef pg_status(PG_CALL* pg_value_reader)(void* cookie, pg_bytes_view view);

static inline uint64_t pg_value_default_limit(void) {
    return PG_DEFAULT_MAX_VALUE_BYTES;
}

PG_API pg_status PG_CALL pg_value_validate(pg_value_kind kind, pg_bytes_view view);
PG_API pg_status PG_CALL pg_value_copy(pg_token scope, pg_value_kind kind, pg_bytes_view view, pg_token* owner);
PG_API pg_status PG_CALL pg_value_read(pg_token owner, pg_value_kind kind, pg_value_reader reader, void* cookie);
PG_API pg_status PG_CALL pg_value_release(pg_token owner);

static inline int pg_value_is_empty(pg_token owner) {
    return !owner.origin[0] && !owner.origin[1] && !owner.context && !owner.ticket;
}

static inline void pg_value_clear(pg_token* owner) {
    if (!pg_value_is_empty(*owner)) {
        const pg_token empty = {{0, 0}, 0, 0};
        (void)pg_value_release(*owner);
        *owner = empty;
    }
}

#ifdef __cplusplus
}
#endif

#endif
