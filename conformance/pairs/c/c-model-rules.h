#ifndef CONFORMANCE_PAIRS_C_MODEL_RULES_H
#define CONFORMANCE_PAIRS_C_MODEL_RULES_H

#include <pairs/buyer.h>
#include <pairs/constants.h>
#include <pairs/level.h>
#include <pairs/order.h>
#include <pairs/page-buyer.h>
#include <pairs/payment.h>

#include "c-arena.h"
#include "c-tables.h"

/* The rules of ModelPartner in C. Every function builds its answer in the arena and can point to the value it received. */
static inline polyglue_list c_next_counts(c_arena* arena, polyglue_list value) {
    const int32_t* const counts = (const int32_t*)value.items;
    int32_t* const next = (int32_t*)c_arena_take(arena, value.count + 1, sizeof(*next));

    for (uint64_t index = 0; index < value.count; ++index) {
        next[index] = counts[value.count - 1 - index];
    }

    next[value.count] = 9;
    return (polyglue_list){next, value.count + 1};
}

static inline polyglue_list c_next_names(c_arena* arena, polyglue_list value) {
    const polyglue_bytes_view* const names = (const polyglue_bytes_view*)value.items;
    polyglue_bytes_view* const next = (polyglue_bytes_view*)c_arena_take(arena, value.count + 1, sizeof(*next));

    for (uint64_t index = 0; index < value.count; ++index) {
        next[index] = names[value.count - 1 - index];
    }

    next[value.count] = polyglue_text("end");
    return (polyglue_list){next, value.count + 1};
}

static inline polyglue_list c_next_rows(c_arena* arena, polyglue_list value) {
    const polyglue_list* const rows = (const polyglue_list*)value.items;
    polyglue_list* const next = (polyglue_list*)c_arena_take(arena, value.count + 1, sizeof(*next));

    for (uint64_t index = 0; index < value.count; ++index) {
        next[index] = rows[value.count - 1 - index];
    }

    next[value.count] = c_next_counts(arena, (polyglue_list){NULL, 0});
    return (polyglue_list){next, value.count + 1};
}

static inline polyglue_list c_next_tags(c_arena* arena, polyglue_list value) {
    const polyglue_bytes_view added = polyglue_text("new");
    const polyglue_bytes_view* const tags = (const polyglue_bytes_view*)value.items;
    polyglue_bytes_view* const next = (polyglue_bytes_view*)c_arena_take(arena, value.count + 1, sizeof(*next));
    uint64_t count = 0;

    for (uint64_t index = 0; index < value.count; ++index) {
        if (!c_view_is(tags[index], added)) {
            next[count++] = tags[index];
        }
    }

    next[count++] = added;
    return (polyglue_list){next, count};
}

static inline polyglue_map c_next_prices(c_arena* arena, polyglue_map value) {
    const int32_t* const prices = (const int32_t*)value.values;
    int32_t* const next = (int32_t*)c_arena_take(arena, value.count, sizeof(*next));

    for (uint64_t index = 0; index < value.count; ++index) {
        next[index] = prices[index] + 1;
    }

    return (polyglue_map){value.keys, next, value.count};
}

static inline polyglue_map c_next_groups(c_arena* arena, polyglue_map value) {
    const polyglue_list* const groups = (const polyglue_list*)value.values;
    polyglue_list* const next = (polyglue_list*)c_arena_take(arena, value.count, sizeof(*next));

    for (uint64_t index = 0; index < value.count; ++index) {
        next[index] = c_next_counts(arena, groups[index]);
    }

    return (polyglue_map){value.keys, next, value.count};
}

/* The memory of a text that a pointer reaches, such as a present optional value. */
static inline const polyglue_bytes_view* c_text_in(c_arena* arena, const char* text) {
    polyglue_bytes_view* const view = (polyglue_bytes_view*)c_arena_take(arena, 1, sizeof(*view));
    *view = polyglue_text(text);
    return view;
}

static inline pairs_payment c_cash(void) {
    return (pairs_payment){PAIRS_PAYMENT_CASH, NULL};
}

static inline pairs_payment c_card(c_arena* arena, const char* number) {
    return (pairs_payment){PAIRS_PAYMENT_CARD, c_text_in(arena, number)};
}

static inline pairs_payment c_next_payment(c_arena* arena, pairs_payment value) {
    if (value.tag == PAIRS_PAYMENT_CASH) {
        return c_card(arena, "paid");
    }

    return c_view_is(*(const polyglue_bytes_view*)value.value, polyglue_text("paid")) ? c_cash() : value;
}

static inline pairs_page_buyer c_next_page(c_arena* arena, pairs_page_buyer value) {
    const pairs_buyer* const buyers = (const pairs_buyer*)value.items.items;
    pairs_buyer* const next = (pairs_buyer*)c_arena_take(arena, value.items.count + 1, sizeof(*next));

    for (uint64_t index = 0; index < value.items.count; ++index) {
        next[index] = buyers[index];
    }

    next[value.items.count] = (pairs_buyer){polyglue_text("last"), PAIRS_LEVEL_HIGH};
    return (pairs_page_buyer){{next, value.items.count + 1}, value.next + 1};
}

/* C has no default arguments, so this host writes the defaults of the module itself. */
static inline void c_order_defaults(pairs_order* order) {
    order->copies = 7;
    order->note = polyglue_text("plain");
    order->limit = PAIRS_LIMIT;
}

static inline pairs_order c_next_order(c_arena* arena, pairs_order value) {
    pairs_order next = value;
    next.counts = c_next_counts(arena, value.counts);
    next.names = c_next_names(arena, value.names);
    next.rows = c_next_rows(arena, value.rows);
    next.tags = c_next_tags(arena, value.tags);
    next.prices = c_next_prices(arena, value.prices);
    next.groups = c_next_groups(arena, value.groups);
    next.payment = c_next_payment(arena, value.payment);
    next.page = c_next_page(arena, value.page);
    c_order_defaults(&next);
    return next;
}

static inline polyglue_list c_reversed_orders(c_arena* arena, polyglue_list value) {
    const pairs_order* const orders = (const pairs_order*)value.items;
    pairs_order* const next = (pairs_order*)c_arena_take(arena, value.count, sizeof(*next));

    for (uint64_t index = 0; index < value.count; ++index) {
        next[index] = orders[value.count - 1 - index];
    }

    return (polyglue_list){next, value.count};
}

static inline const polyglue_bytes_view* c_next_note(c_arena* arena, const polyglue_bytes_view* value) {
    if (!value) {
        return c_text_in(arena, "found");
    }

    return c_view_is(*value, polyglue_text("found")) ? NULL : value;
}

/* A missing buyer is NULL. */
static inline polyglue_list c_next_buyers(c_arena* arena, polyglue_list value) {
    const pairs_buyer* const* const buyers = (const pairs_buyer* const*)value.items;
    const pairs_buyer** const next = (const pairs_buyer**)c_arena_take(arena, value.count + 1, sizeof(*next));

    for (uint64_t index = 0; index < value.count; ++index) {
        next[index] = buyers[value.count - 1 - index];
    }

    next[value.count] = NULL;
    return (polyglue_list){next, value.count + 1};
}

static inline polyglue_result c_fine(c_arena* arena) {
    return (polyglue_result){0, c_text_in(arena, "fine")};
}

static inline polyglue_result c_refused(c_arena* arena, pairs_level level) {
    pairs_level* const error = (pairs_level*)c_arena_take(arena, 1, sizeof(*error));
    *error = level;
    return (polyglue_result){1, error};
}

static inline polyglue_result c_next_outcome(c_arena* arena, polyglue_result value) {
    if (!value.failed) {
        return c_view_is(*(const polyglue_bytes_view*)value.value, polyglue_text("fine")) ? c_refused(arena, PAIRS_LEVEL_HIGH) : value;
    }

    return *(const pairs_level*)value.value == PAIRS_LEVEL_HIGH ? c_fine(arena) : value;
}

static inline polyglue_result c_done(void) {
    return (polyglue_result){0, NULL};
}

static inline polyglue_result c_text_error(c_arena* arena, const char* error) {
    return (polyglue_result){1, c_text_in(arena, error)};
}

static inline polyglue_result c_next_done(c_arena* arena, polyglue_result value) {
    if (!value.failed) {
        return c_text_error(arena, "undone");
    }

    return c_view_is(*(const polyglue_bytes_view*)value.value, polyglue_text("undone")) ? c_done() : value;
}

static inline polyglue_result c_next_pages(c_arena* arena, polyglue_result value) {
    if (value.failed) {
        return value;
    }

    pairs_page_buyer* const next = (pairs_page_buyer*)c_arena_take(arena, 1, sizeof(*next));
    *next = c_next_page(arena, *(const pairs_page_buyer*)value.value);
    return (polyglue_result){0, next};
}

#endif
