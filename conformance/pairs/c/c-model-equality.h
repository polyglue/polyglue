#ifndef CONFORMANCE_PAIRS_C_MODEL_EQUALITY_H
#define CONFORMANCE_PAIRS_C_MODEL_EQUALITY_H

#include "c-tables.h"

/* Compares the values a call returned, which their caller owns, with the values the caller expects. */
static inline polyglue_status POLYGLUE_CALL c_compare_text(void* cookie, polyglue_bytes_view view) {
    return c_view_is(view, *(const polyglue_bytes_view*)cookie) ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;
}

static inline int c_same_text(polyglue_token owner, polyglue_bytes_view expected) {
    return polyglue_value_read(owner, POLYGLUE_VALUE_UTF8, c_compare_text, &expected, NULL) == POLYGLUE_OK;
}

static inline polyglue_status POLYGLUE_CALL c_compare_numbers(void* cookie, polyglue_array_view view) {
    const polyglue_array_view* const expected = (const polyglue_array_view*)cookie;
    const int same = view.count == expected->count && (view.count == 0 || memcmp(view.data, expected->data, (size_t)view.count * sizeof(int32_t)) == 0);
    return same ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;
}

static inline int c_same_numbers(polyglue_token owner, polyglue_scalar_kind kind, const int32_t* data, uint64_t count) {
    polyglue_array_view expected = {data, count};
    return polyglue_array_read(owner, kind, c_compare_numbers, &expected, NULL) == POLYGLUE_OK;
}

static inline int c_same_counts(const polyglue_token* owner, pairs_array_int32 expected) {
    return c_same_numbers(*owner, POLYGLUE_SCALAR_I32, expected.data, expected.count);
}

static inline polyglue_status POLYGLUE_CALL c_compare_names(void* cookie, const polyglue_list_access* access) {
    const pairs_list_string* const expected = (const pairs_list_string*)cookie;

    if (polyglue_list_count(access) != expected->count) {
        return POLYGLUE_PROVIDER_FAILED;
    }

    for (uint64_t index = 0; index < expected->count; ++index) {
        polyglue_bytes_view name = {NULL, 0};

        if (polyglue_list_get(access, index, &name, NULL) != POLYGLUE_OK || !c_view_is(name, expected->elements[index])) {
            return POLYGLUE_PROVIDER_FAILED;
        }
    }

    return POLYGLUE_OK;
}

static inline int c_same_names(const polyglue_token* owner, pairs_list_string expected) {
    return polyglue_list_read(*owner, POLYGLUE_LIST_UTF8, c_compare_names, &expected, NULL) == POLYGLUE_OK;
}

static inline int c_same_rows(const pairs_list_list_int32_owned* owned, pairs_list_list_int32 expected) {
    int same = owned->count == expected.count;

    for (uint64_t index = 0; same && index < expected.count; ++index) {
        same = c_same_numbers(owned->items[index], POLYGLUE_LIST_I32, expected.items[index].data, expected.items[index].count);
    }

    return same;
}

/* Sets and maps have no order. The keys of both sides are unique, so equal counts and one match for every expected key prove that they are the same. */
#define C_SAME_KEYED(name, owned_type, type, matches)                          \
    static inline int c_same_##name(const owned_type* owned, type expected) {  \
        int same = owned->count == expected.count;                             \
                                                                               \
        for (uint64_t index = 0; same && index < expected.count; ++index) {    \
            same = 0;                                                          \
                                                                               \
            for (uint64_t other = 0; !same && other < owned->count; ++other) { \
                same = matches(owned->items[other], expected.items[index]);    \
            }                                                                  \
        }                                                                      \
                                                                               \
        return same;                                                           \
    }

#define C_SAME_PRICE(left, right) (c_same_text((left).key, (right).key) && (left).value == (right).value)
#define C_SAME_GROUP(left, right) (c_same_text((left).key, (right).key) && c_same_numbers((left).value, POLYGLUE_LIST_I32, (right).value.data, (right).value.count))

C_SAME_KEYED(tags, pairs_set_string_owned, pairs_set_string, c_same_text)
C_SAME_KEYED(prices, pairs_map_6_string_int32_owned, pairs_map_6_string_int32, C_SAME_PRICE)
C_SAME_KEYED(groups, pairs_map_6_string_list_int32_owned, pairs_map_6_string_list_int32, C_SAME_GROUP)

static inline int c_same_payment(const pairs_payment_owned* owned, pairs_payment expected) {
    return owned->initialized && owned->tag == expected.tag && (expected.tag == PAIRS_PAYMENT_CASH || c_same_text(owned->payload.card, expected.payload.card));
}

static inline int c_same_buyer(const pairs_buyer_owned* owned, pairs_buyer expected) {
    return c_same_text(owned->name, expected.name) && owned->level == expected.level;
}

static inline int c_same_page(const pairs_page_buyer_owned* owned, pairs_page_buyer expected) {
    int same = owned->next == expected.next && owned->items.count == expected.items.count;

    for (uint64_t index = 0; same && index < expected.items.count; ++index) {
        same = c_same_buyer(&owned->items.items[index], expected.items.items[index]);
    }

    return same;
}

static inline int c_same_order(const pairs_order_owned* owned, pairs_order expected) {
    const int lists = c_same_counts(&owned->counts, expected.counts) && c_same_names(&owned->names, expected.names) && c_same_rows(&owned->rows, expected.rows);
    const int keyed = c_same_tags(&owned->tags, expected.tags) && c_same_prices(&owned->prices, expected.prices) && c_same_groups(&owned->groups, expected.groups);
    const int models = c_same_buyer(&owned->buyer, expected.buyer) && c_same_payment(&owned->payment, expected.payment) && c_same_page(&owned->page, expected.page);
    const int defaults = owned->copies == expected.copies && c_same_text(owned->note, expected.note) && owned->limit == expected.limit;
    return lists && keyed && models && defaults;
}

static inline int c_same_note(const pairs_optional_string_owned* owned, pairs_optional_string expected) {
    return owned->initialized && owned->present == expected.present && (!expected.present || c_same_text(owned->value, expected.value));
}

static inline int c_same_buyers(const pairs_list_optional_buyer_owned* owned, pairs_list_optional_buyer expected) {
    int same = owned->count == expected.count;

    for (uint64_t index = 0; same && index < expected.count; ++index) {
        same = owned->items[index].present == expected.items[index].present && (!expected.items[index].present || c_same_buyer(&owned->items[index].value, expected.items[index].value));
    }

    return same;
}

static inline int c_same_outcome(const pairs_result_6_string_level_owned* owned, pairs_result_6_string_level expected) {
    return owned->initialized && owned->tag == expected.tag && (expected.tag == 0 ? c_same_text(owned->payload.success, expected.payload.success) : owned->payload.failure == expected.payload.failure);
}

static inline int c_same_done(const pairs_result_4_void_string_owned* owned, pairs_result_4_void_string expected) {
    return owned->initialized && owned->tag == expected.tag && (expected.tag == 0 || c_same_text(owned->payload.failure, expected.payload.failure));
}

static inline int c_same_pages(const pairs_result_10_page_buyer_string_owned* owned, pairs_result_10_page_buyer_string expected) {
    return owned->initialized && owned->tag == expected.tag && (expected.tag == 0 ? c_same_page(&owned->payload.success, expected.payload.success) : c_same_text(owned->payload.failure, expected.payload.failure));
}

#endif
