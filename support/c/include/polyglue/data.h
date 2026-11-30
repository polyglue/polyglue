#ifndef POLYGLUE_DATA_H
#define POLYGLUE_DATA_H

#include <polyglue/value.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PG_MAX_OWNED_BUFFER_BYTES UINT64_C(268435456)

typedef struct pg_mutable_bytes_view {
    uint8_t* data;
    uint64_t size;
} pg_mutable_bytes_view;

typedef void(PG_CALL* pg_data_deleter)(void* cookie, uint8_t* data, uint64_t size);
typedef pg_status(PG_CALL* pg_data_reader)(void* cookie, pg_bytes_view view);
typedef pg_status(PG_CALL* pg_data_writer)(void* cookie, pg_mutable_bytes_view view);

PG_API pg_status PG_CALL pg_data_allocate(pg_token scope, uint64_t size, pg_token* owner);
PG_API pg_status PG_CALL pg_data_copy(pg_token scope, pg_bytes_view bytes, pg_token* owner);
PG_API pg_status PG_CALL pg_data_adopt(pg_token scope, uint8_t* data, uint64_t size, pg_data_deleter deleter, void* cookie, pg_token* owner);
PG_API pg_status PG_CALL pg_data_slice(pg_token owner, uint64_t offset, uint64_t length, pg_token* slice);
PG_API pg_status PG_CALL pg_data_retain(pg_token owner, pg_token* retained);
PG_API pg_status PG_CALL pg_data_release(pg_token owner);
PG_API pg_status PG_CALL pg_data_size(pg_token owner, uint64_t* size);
PG_API pg_status PG_CALL pg_data_read(pg_token owner, pg_data_reader reader, void* cookie);
PG_API pg_status PG_CALL pg_data_write(pg_token owner, pg_data_writer writer, void* cookie);
PG_API void PG_CALL pg_data_copy_count(uint64_t* copies, uint64_t* bytes);

static inline void pg_data_clear(pg_token* owner) {
    if (!pg_provider_is_empty(*owner)) {
        const pg_token empty = {{0, 0}, 0, 0};
        (void)pg_data_release(*owner);
        *owner = empty;
    }
}

#ifdef __cplusplus
}
#endif

#endif
