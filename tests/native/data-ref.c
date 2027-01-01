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
    polyglue_token owner;
    polyglue_token other;
    int deleted;
    uint8_t seen[8];
    uint64_t size;
} Access;

static int deletions = 0;

static void POLYGLUE_CALL delete_buffer(void* cookie, uint8_t* data, uint64_t size) {
    uint64_t copies = 0;
    (void)cookie;
    (void)size;
    polyglue_data_copy_count(&copies, NULL);
    free(data);
    ++deletions;
}

static polyglue_status POLYGLUE_CALL fill(void* cookie, polyglue_mutable_bytes_view view) {
    Access* access = cookie;
    polyglue_token blocked = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_data_retain(access->owner, &blocked, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_data_release(access->owner, NULL) == POLYGLUE_INVALID_STATE);

    for (uint64_t index = 0; index < view.size; ++index) {
        view.data[index] = (uint8_t)(index + 1);
    }

    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL inspect(void* cookie, polyglue_bytes_view view) {
    Access* access = cookie;
    access->size = view.size;
    memcpy(access->seen, view.data, (size_t)view.size);

    if (access->other.ticket != 0) {
        CHECK(polyglue_data_release(access->other, NULL) == POLYGLUE_OK);
        access->deleted = deletions;
    }

    return POLYGLUE_OK;
}

int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    polyglue_token retained = POLYGLUE_TOKEN_INIT;
    polyglue_token slice = POLYGLUE_TOKEN_INIT;
    polyglue_token adopted = POLYGLUE_TOKEN_INIT;
    polyglue_token copied = POLYGLUE_TOKEN_INIT;
    polyglue_token invalid = POLYGLUE_TOKEN_INIT;
    uint64_t size = 0;
    uint64_t copies = 0;
    uint64_t bytes = 0;
    Access access = {0};
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);

    CHECK(polyglue_data_allocate(context, 4, &owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_read(owner, inspect, &access, NULL) == POLYGLUE_OK && access.size == 4 && access.seen[0] == 0 && access.seen[3] == 0);
    access.owner = owner;
    CHECK(polyglue_data_write(owner, fill, &access, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_read(owner, inspect, &access, NULL) == POLYGLUE_OK && access.seen[0] == 1 && access.seen[3] == 4);

    CHECK(polyglue_data_retain(owner, &retained, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_write(owner, fill, &access, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_data_write(retained, fill, &access, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_data_slice(retained, 1, 2, &slice, NULL) == POLYGLUE_OK && polyglue_data_size(slice, &size, NULL) == POLYGLUE_OK && size == 2);
    CHECK(polyglue_data_slice(retained, 3, 2, &invalid, NULL) == POLYGLUE_INVALID_ARGUMENT && invalid.ticket == 0);
    CHECK(polyglue_data_slice(retained, UINT64_MAX, 2, &invalid, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_data_release(owner, NULL) == POLYGLUE_OK && polyglue_data_release(owner, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_data_release(retained, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_read(slice, inspect, &access, NULL) == POLYGLUE_OK && access.size == 2 && access.seen[0] == 2 && access.seen[1] == 3);
    CHECK(polyglue_data_release(slice, NULL) == POLYGLUE_OK);

    uint8_t* memory = malloc(3);
    memcpy(memory, "abc", 3);
    CHECK(polyglue_data_adopt(context, memory, 3, NULL, NULL, &adopted, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_data_adopt(context, memory, 3, delete_buffer, NULL, &adopted, NULL) == POLYGLUE_OK);
    access = (Access){0};
    CHECK(polyglue_data_retain(adopted, &access.other, NULL) == POLYGLUE_OK);
    CHECK(polyglue_data_release(adopted, NULL) == POLYGLUE_OK && deletions == 0);
    CHECK(polyglue_data_read(access.other, inspect, &access, NULL) == POLYGLUE_OK);
    CHECK(access.deleted == 0 && deletions == 1 && access.seen[2] == 'c');

    // A loan reaches the lender's bytes only until it is revoked, through its own owner and through every owner derived from it.
    uint8_t lentBytes[3] = {7, 8, 9};
    polyglue_token lent = POLYGLUE_TOKEN_INIT;
    polyglue_token derived = POLYGLUE_TOKEN_INIT;
    access.other = (polyglue_token){0};
    CHECK(polyglue_data_lend(context, lentBytes, 3, 2, &lent, NULL) == POLYGLUE_INVALID_ARGUMENT && polyglue_data_lend(context, NULL, 3, 0, &lent, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_data_lend(context, lentBytes, 3, 0, &lent, NULL) == POLYGLUE_OK);
    access.owner = lent;
    CHECK(polyglue_data_write(lent, fill, &access, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_data_retain(lent, &derived, NULL) == POLYGLUE_OK && polyglue_data_read(derived, inspect, &access, NULL) == POLYGLUE_OK && access.seen[2] == 9);
    CHECK(polyglue_data_release(lent, NULL) == POLYGLUE_INVALID_STATE && polyglue_data_revoke(derived, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(polyglue_data_revoke(lent, NULL) == POLYGLUE_OK && polyglue_data_revoke(lent, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_data_read(derived, inspect, &access, NULL) == POLYGLUE_STALE_HANDLE && polyglue_data_size(derived, &size, NULL) == POLYGLUE_STALE_HANDLE && polyglue_data_slice(derived, 0, 1, &invalid, NULL) == POLYGLUE_STALE_HANDLE);
    CHECK(polyglue_data_release(derived, NULL) == POLYGLUE_OK);
    lent = (polyglue_token){0};
    CHECK(polyglue_data_lend(context, lentBytes, 3, 1, &lent, NULL) == POLYGLUE_OK);
    access.owner = lent;
    CHECK(polyglue_data_write(lent, fill, &access, NULL) == POLYGLUE_OK && lentBytes[0] == 1 && lentBytes[2] == 3);
    CHECK(polyglue_data_revoke(lent, NULL) == POLYGLUE_OK);

    polyglue_data_copy_count(&copies, &bytes);
    const polyglue_bytes_view text = {(const uint8_t*)"hello", 5};
    CHECK(polyglue_data_copy(context, text, &copied, NULL) == POLYGLUE_OK);
    retained = (polyglue_token){0};
    slice = (polyglue_token){0};
    CHECK(polyglue_data_retain(copied, &retained, NULL) == POLYGLUE_OK && polyglue_data_slice(copied, 0, 1, &slice, NULL) == POLYGLUE_OK);
    uint64_t afterCopies = 0;
    uint64_t afterBytes = 0;
    polyglue_data_copy_count(&afterCopies, &afterBytes);
    CHECK(afterCopies == copies + 1 && afterBytes == bytes + 5);

    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_DRAIN_PENDING);
    CHECK(polyglue_data_retain(copied, &invalid, NULL) == POLYGLUE_CLOSED_CONTEXT);
    memory = malloc(1);
    CHECK(polyglue_data_adopt(context, memory, 1, delete_buffer, NULL, &invalid, NULL) == POLYGLUE_CLOSED_CONTEXT && deletions == 1);
    free(memory);
    CHECK(polyglue_data_release(copied, NULL) == POLYGLUE_OK && polyglue_data_release(retained, NULL) == POLYGLUE_OK && polyglue_data_release(slice, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK && polyglue_context_release(context, NULL) == POLYGLUE_OK);
    return 0;
}
