#ifndef CONFORMANCE_PAIRS_C_MODEL_RULES_H
#define CONFORMANCE_PAIRS_C_MODEL_RULES_H

#include "c-arena.h"
#include "c-tables.h"

/* The rules of ModelPartner in C. Every function builds its answer in the arena and can point to the value it received. */
static inline int32_t* c_next_numbers(c_arena* arena, const int32_t* data, uint64_t count) {
    int32_t* numbers = (int32_t*)c_arena_take(arena, count + 1, sizeof(*numbers));

    for (uint64_t index = 0; index < count; ++index) {
        numbers[index] = data[count - 1 - index];
    }

    numbers[count] = 9;
    return numbers;
}

static inline pairs_array_int32 c_next_counts(c_arena* arena, pairs_array_int32 value) {
    const pairs_array_int32 next = {c_next_numbers(arena, value.data, value.count), value.count + 1};
    return next;
}

static inline pairs_list_string c_next_names(c_arena* arena, pairs_list_string value) {
    polyglue_bytes_view* names = (polyglue_bytes_view*)c_arena_take(arena, value.count + 1, sizeof(*names));

    for (uint64_t index = 0; index < value.count; ++index) {
        names[index] = value.elements[value.count - 1 - index];
    }

    names[value.count] = polyglue_error_text("end");
    const pairs_list_string next = {names, value.count + 1};
    return next;
}

static inline pairs_list_list_int32 c_next_rows(c_arena* arena, pairs_list_list_int32 value) {
    pairs_list_int32* rows = (pairs_list_int32*)c_arena_take(arena, value.count + 1, sizeof(*rows));

    for (uint64_t index = 0; index < value.count; ++index) {
        rows[index] = value.items[value.count - 1 - index];
    }

    rows[value.count].data = c_next_numbers(arena, NULL, 0);
    rows[value.count].count = 1;
    const pairs_list_list_int32 next = {rows, value.count + 1};
    return next;
}

static inline pairs_set_string c_next_tags(c_arena* arena, pairs_set_string value) {
    const polyglue_bytes_view added = polyglue_error_text("new");
    polyglue_bytes_view* tags = (polyglue_bytes_view*)c_arena_take(arena, value.count + 1, sizeof(*tags));
    uint64_t count = 0;

    for (uint64_t index = 0; index < value.count; ++index) {
        if (!c_view_is(value.items[index], added)) {
            tags[count++] = value.items[index];
        }
    }

    tags[count++] = added;
    const pairs_set_string next = {tags, count};
    return next;
}

static inline pairs_map_6_string_int32 c_next_prices(c_arena* arena, pairs_map_6_string_int32 value) {
    pairs_map_6_string_int32_entry* prices = (pairs_map_6_string_int32_entry*)c_arena_take(arena, value.count, sizeof(*prices));

    for (uint64_t index = 0; index < value.count; ++index) {
        prices[index].key = value.items[index].key;
        prices[index].value = value.items[index].value + 1;
    }

    const pairs_map_6_string_int32 next = {prices, value.count};
    return next;
}

static inline pairs_map_6_string_list_int32 c_next_groups(c_arena* arena, pairs_map_6_string_list_int32 value) {
    pairs_map_6_string_list_int32_entry* groups = (pairs_map_6_string_list_int32_entry*)c_arena_take(arena, value.count, sizeof(*groups));

    for (uint64_t index = 0; index < value.count; ++index) {
        const pairs_list_int32 group = value.items[index].value;
        groups[index].key = value.items[index].key;
        groups[index].value.data = c_next_numbers(arena, group.data, group.count);
        groups[index].value.count = group.count + 1;
    }

    const pairs_map_6_string_list_int32 next = {groups, value.count};
    return next;
}

static inline pairs_payment c_cash(void) {
    pairs_payment payment;
    memset(&payment, 0, sizeof(payment));
    payment.tag = PAIRS_PAYMENT_CASH;
    return payment;
}

static inline pairs_payment c_card(const char* number) {
    pairs_payment payment = c_cash();
    payment.tag = PAIRS_PAYMENT_CARD;
    payment.payload.card = polyglue_error_text(number);
    return payment;
}

static inline pairs_payment c_next_payment(c_arena* arena, pairs_payment value) {
    (void)arena;

    if (value.tag == PAIRS_PAYMENT_CASH) {
        return c_card("paid");
    }

    return c_view_is(value.payload.card, polyglue_error_text("paid")) ? c_cash() : value;
}

static inline pairs_page_buyer c_next_page(c_arena* arena, pairs_page_buyer value) {
    pairs_buyer* buyers = (pairs_buyer*)c_arena_take(arena, value.items.count + 1, sizeof(*buyers));

    for (uint64_t index = 0; index < value.items.count; ++index) {
        buyers[index] = value.items.items[index];
    }

    buyers[value.items.count].name = polyglue_error_text("last");
    buyers[value.items.count].level = PAIRS_LEVEL_HIGH;
    const pairs_page_buyer next = {{buyers, value.items.count + 1}, value.next + 1};
    return next;
}

/* C has no default arguments, so this host writes the defaults of the module itself. */
static inline void c_order_defaults(pairs_order* order) {
    order->copies = 7;
    order->note = polyglue_error_text("plain");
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

static inline pairs_list_order c_reversed_orders(c_arena* arena, pairs_list_order value) {
    pairs_order* orders = (pairs_order*)c_arena_take(arena, value.count, sizeof(*orders));

    for (uint64_t index = 0; index < value.count; ++index) {
        orders[index] = value.items[value.count - 1 - index];
    }

    const pairs_list_order next = {orders, value.count};
    return next;
}

static inline pairs_optional_string c_note(const char* text) {
    pairs_optional_string note;
    memset(&note, 0, sizeof(note));

    if (text) {
        note.present = 1;
        note.value = polyglue_error_text(text);
    }

    return note;
}

static inline pairs_optional_string c_next_note(c_arena* arena, pairs_optional_string value) {
    (void)arena;

    if (!value.present) {
        return c_note("found");
    }

    return c_view_is(value.value, polyglue_error_text("found")) ? c_note(NULL) : value;
}

static inline pairs_list_optional_buyer c_next_buyers(c_arena* arena, pairs_list_optional_buyer value) {
    pairs_optional_buyer* buyers = (pairs_optional_buyer*)c_arena_take(arena, value.count + 1, sizeof(*buyers));

    for (uint64_t index = 0; index < value.count; ++index) {
        buyers[index] = value.items[value.count - 1 - index];
    }

    const pairs_list_optional_buyer next = {buyers, value.count + 1};
    return next;
}

#define C_SUCCESS 0u
#define C_FAILURE 1u

static inline pairs_result_6_string_level c_fine(void) {
    pairs_result_6_string_level outcome;
    memset(&outcome, 0, sizeof(outcome));
    outcome.initialized = 1;
    outcome.tag = C_SUCCESS;
    outcome.payload.success = polyglue_error_text("fine");
    return outcome;
}

static inline pairs_result_6_string_level c_refused(pairs_level level) {
    pairs_result_6_string_level outcome;
    memset(&outcome, 0, sizeof(outcome));
    outcome.initialized = 1;
    outcome.tag = C_FAILURE;
    outcome.payload.failure = level;
    return outcome;
}

static inline pairs_result_6_string_level c_next_outcome(c_arena* arena, pairs_result_6_string_level value) {
    (void)arena;

    if (value.tag == C_SUCCESS) {
        return c_view_is(value.payload.success, polyglue_error_text("fine")) ? c_refused(PAIRS_LEVEL_HIGH) : value;
    }

    return value.payload.failure == PAIRS_LEVEL_HIGH ? c_fine() : value;
}

static inline pairs_result_4_void_string c_done(const char* error) {
    pairs_result_4_void_string done;
    memset(&done, 0, sizeof(done));
    done.initialized = 1;
    done.tag = C_SUCCESS;

    if (error) {
        done.tag = C_FAILURE;
        done.payload.failure = polyglue_error_text(error);
    }

    return done;
}

static inline pairs_result_4_void_string c_next_done(c_arena* arena, pairs_result_4_void_string value) {
    (void)arena;

    if (value.tag == C_SUCCESS) {
        return c_done("undone");
    }

    return c_view_is(value.payload.failure, polyglue_error_text("undone")) ? c_done(NULL) : value;
}

static inline pairs_result_10_page_buyer_string c_next_pages(c_arena* arena, pairs_result_10_page_buyer_string value) {
    if (value.tag == C_SUCCESS) {
        value.payload.success = c_next_page(arena, value.payload.success);
    }

    return value;
}

#endif
