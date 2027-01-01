#ifndef CONFORMANCE_PAIRS_C_MODEL_EQUALITY_H
#define CONFORMANCE_PAIRS_C_MODEL_EQUALITY_H

#include <pairs/buyer.h>
#include <pairs/level.h>
#include <pairs/order.h>
#include <pairs/page-buyer.h>
#include <pairs/payment.h>

#include "c-tables.h"

/* Compares the values a call returned with the values the caller expects. */
static inline int c_same_text(const void* left, const void* right) {
    return c_view_is(*(const polyglue_bytes_view*)left, *(const polyglue_bytes_view*)right);
}

static inline int c_same_number(const void* left, const void* right) {
    return *(const int32_t*)left == *(const int32_t*)right;
}

typedef int (*c_same)(const void* left, const void* right);

static inline const void* c_item(const void* items, uint64_t index, size_t size) {
    return (const uint8_t*)items + index * size;
}

static inline int c_same_items(polyglue_list left, polyglue_list right, size_t size, c_same same) {
    int equal = left.count == right.count;

    for (uint64_t index = 0; equal && index < right.count; ++index) {
        equal = same(c_item(left.items, index, size), c_item(right.items, index, size));
    }

    return equal;
}

static inline int c_same_counts(polyglue_list left, polyglue_list right) {
    return c_same_items(left, right, sizeof(int32_t), c_same_number);
}

static inline int c_same_names(polyglue_list left, polyglue_list right) {
    return c_same_items(left, right, sizeof(polyglue_bytes_view), c_same_text);
}

static inline int c_same_group(const void* left, const void* right) {
    return c_same_counts(*(const polyglue_list*)left, *(const polyglue_list*)right);
}

static inline int c_same_rows(polyglue_list left, polyglue_list right) {
    return c_same_items(left, right, sizeof(polyglue_list), c_same_group);
}

/* Maps have no order. The keys of both sides are unique, so equal counts and one match for every expected key prove that they are the same. A set is a map without values. */
static inline int c_same_entries(polyglue_map left, polyglue_map right, size_t size, c_same same) {
    int equal = left.count == right.count;

    for (uint64_t index = 0; equal && index < right.count; ++index) {
        const void* const key = c_item(right.keys, index, sizeof(polyglue_bytes_view));
        equal = 0;

        for (uint64_t other = 0; !equal && other < left.count; ++other) {
            equal = c_same_text(c_item(left.keys, other, sizeof(polyglue_bytes_view)), key) && (!same || same(c_item(left.values, other, size), c_item(right.values, index, size)));
        }
    }

    return equal;
}

static inline int c_same_tags(polyglue_list left, polyglue_list right) {
    return c_same_entries((polyglue_map){left.items, NULL, left.count}, (polyglue_map){right.items, NULL, right.count}, 0, NULL);
}

static inline int c_same_prices(polyglue_map left, polyglue_map right) {
    return c_same_entries(left, right, sizeof(int32_t), c_same_number);
}

static inline int c_same_groups(polyglue_map left, polyglue_map right) {
    return c_same_entries(left, right, sizeof(polyglue_list), c_same_group);
}

static inline int c_same_payment(pairs_payment left, pairs_payment right) {
    return left.tag == right.tag && (right.tag == PAIRS_PAYMENT_CASH || c_same_text(left.value, right.value));
}

static inline int c_same_buyer(const void* left, const void* right) {
    const pairs_buyer* const buyer = (const pairs_buyer*)left;
    const pairs_buyer* const expected = (const pairs_buyer*)right;
    return c_view_is(buyer->name, expected->name) && buyer->level == expected->level;
}

static inline int c_same_page(pairs_page_buyer left, pairs_page_buyer right) {
    return left.next == right.next && c_same_items(left.items, right.items, sizeof(pairs_buyer), c_same_buyer);
}

static inline int c_same_order(pairs_order left, pairs_order right) {
    const int lists = c_same_counts(left.counts, right.counts) && c_same_names(left.names, right.names) && c_same_rows(left.rows, right.rows);
    const int keyed = c_same_tags(left.tags, right.tags) && c_same_prices(left.prices, right.prices) && c_same_groups(left.groups, right.groups);
    const int models = c_same_buyer(&left.buyer, &right.buyer) && c_same_payment(left.payment, right.payment) && c_same_page(left.page, right.page);
    const int defaults = left.copies == right.copies && c_view_is(left.note, right.note) && left.limit == right.limit;
    return lists && keyed && models && defaults;
}

/* A missing optional value is NULL. */
static inline int c_same_note(const polyglue_bytes_view* left, const polyglue_bytes_view* right) {
    return left && right ? c_view_is(*left, *right) : left == right;
}

static inline int c_same_optional_buyer(const void* left, const void* right) {
    const pairs_buyer* const buyer = *(const pairs_buyer* const*)left;
    const pairs_buyer* const expected = *(const pairs_buyer* const*)right;
    return buyer && expected ? c_same_buyer(buyer, expected) : buyer == expected;
}

static inline int c_same_buyers(polyglue_list left, polyglue_list right) {
    return c_same_items(left, right, sizeof(const pairs_buyer*), c_same_optional_buyer);
}

static inline int c_same_outcome(polyglue_result left, polyglue_result right) {
    return left.failed == right.failed && (right.failed ? *(const pairs_level*)left.value == *(const pairs_level*)right.value : c_same_text(left.value, right.value));
}

static inline int c_same_done(polyglue_result left, polyglue_result right) {
    return left.failed == right.failed && (!right.failed || c_same_text(left.value, right.value));
}

static inline int c_same_pages(polyglue_result left, polyglue_result right) {
    return left.failed == right.failed && (right.failed ? c_same_text(left.value, right.value) : c_same_page(*(const pairs_page_buyer*)left.value, *(const pairs_page_buyer*)right.value));
}

#endif
