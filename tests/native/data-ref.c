#include <polyglue/data.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

typedef struct Access {
    pg_token owner;
    pg_token other;
    int deleted;
    uint8_t seen[8];
    uint64_t size;
} Access;

static int deletions = 0;

static void PG_CALL delete_buffer(void* cookie, uint8_t* data, uint64_t size) {
    uint64_t copies = 0;
    (void)cookie;
    (void)size;
    pg_data_copy_count(&copies, NULL);
    free(data);
    ++deletions;
}

static pg_status PG_CALL fill(void* cookie, pg_mutable_bytes_view view) {
    Access* access = cookie;
    pg_token blocked = {0};
    CHECK(pg_data_retain(access->owner, &blocked) == PG_INVALID_STATE);
    CHECK(pg_data_release(access->owner) == PG_INVALID_STATE);

    for (uint64_t index = 0; index < view.size; ++index) {
        view.data[index] = (uint8_t)(index + 1);
    }

    return PG_OK;
}

static pg_status PG_CALL inspect(void* cookie, pg_bytes_view view) {
    Access* access = cookie;
    access->size = view.size;
    memcpy(access->seen, view.data, (size_t)view.size);

    if (access->other.ticket != 0) {
        CHECK(pg_data_release(access->other) == PG_OK);
        access->deleted = deletions;
    }

    return PG_OK;
}

int main(void) {
    pg_token context = {0};
    pg_token owner = {0};
    pg_token retained = {0};
    pg_token slice = {0};
    pg_token adopted = {0};
    pg_token copied = {0};
    pg_token invalid = {0};
    uint64_t size = 0;
    uint64_t copies = 0;
    uint64_t bytes = 0;
    Access access = {0};
    CHECK(pg_context_open(&context) == PG_OK);

    CHECK(pg_data_allocate(context, 4, &owner) == PG_OK);
    CHECK(pg_data_read(owner, inspect, &access) == PG_OK && access.size == 4 && access.seen[0] == 0 && access.seen[3] == 0);
    access.owner = owner;
    CHECK(pg_data_write(owner, fill, &access) == PG_OK);
    CHECK(pg_data_read(owner, inspect, &access) == PG_OK && access.seen[0] == 1 && access.seen[3] == 4);

    CHECK(pg_data_retain(owner, &retained) == PG_OK);
    CHECK(pg_data_write(owner, fill, &access) == PG_INVALID_STATE);
    CHECK(pg_data_write(retained, fill, &access) == PG_INVALID_STATE);
    CHECK(pg_data_slice(retained, 1, 2, &slice) == PG_OK && pg_data_size(slice, &size) == PG_OK && size == 2);
    CHECK(pg_data_slice(retained, 3, 2, &invalid) == PG_INVALID_ARGUMENT && invalid.ticket == 0);
    CHECK(pg_data_slice(retained, UINT64_MAX, 2, &invalid) == PG_INVALID_ARGUMENT);
    CHECK(pg_data_release(owner) == PG_OK && pg_data_release(owner) == PG_STALE_HANDLE);
    CHECK(pg_data_release(retained) == PG_OK);
    CHECK(pg_data_read(slice, inspect, &access) == PG_OK && access.size == 2 && access.seen[0] == 2 && access.seen[1] == 3);
    CHECK(pg_data_release(slice) == PG_OK);

    uint8_t* memory = malloc(3);
    memcpy(memory, "abc", 3);
    CHECK(pg_data_adopt(context, memory, 3, NULL, NULL, &adopted) == PG_INVALID_ARGUMENT);
    CHECK(pg_data_adopt(context, memory, 3, delete_buffer, NULL, &adopted) == PG_OK);
    access = (Access){0};
    CHECK(pg_data_retain(adopted, &access.other) == PG_OK);
    CHECK(pg_data_release(adopted) == PG_OK && deletions == 0);
    CHECK(pg_data_read(access.other, inspect, &access) == PG_OK);
    CHECK(access.deleted == 0 && deletions == 1 && access.seen[2] == 'c');

    pg_data_copy_count(&copies, &bytes);
    const pg_bytes_view text = {(const uint8_t*)"hello", 5};
    CHECK(pg_data_copy(context, text, &copied) == PG_OK);
    retained = (pg_token){0};
    slice = (pg_token){0};
    CHECK(pg_data_retain(copied, &retained) == PG_OK && pg_data_slice(copied, 0, 1, &slice) == PG_OK);
    uint64_t after_copies = 0;
    uint64_t after_bytes = 0;
    pg_data_copy_count(&after_copies, &after_bytes);
    CHECK(after_copies == copies + 1 && after_bytes == bytes + 5);

    CHECK(pg_context_close(context) == PG_DRAIN_PENDING);
    CHECK(pg_data_retain(copied, &invalid) == PG_CLOSED_CONTEXT);
    memory = malloc(1);
    CHECK(pg_data_adopt(context, memory, 1, delete_buffer, NULL, &invalid) == PG_CLOSED_CONTEXT && deletions == 1);
    free(memory);
    CHECK(pg_data_release(copied) == PG_OK && pg_data_release(retained) == PG_OK && pg_data_release(slice) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    return 0;
}
