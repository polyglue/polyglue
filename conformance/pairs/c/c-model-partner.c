#include <pairs/constants.h>
#include <pairs/model-partner.h>
#include <pairs/order.h>
#include <pairs/page-buyer.h>
#include <pairs/payment.h>

#include "c-host.h"
#include "c-model-rules.h"

/* Defines the next and echo operations of a value with a rule. */
#define C_MODEL_OPERATIONS(name, type)                                                                                      \
    static polyglue_status next_##name(void* cookie, type value, polyglue_reply* reply, polyglue_error_details** details) { \
        (void)cookie;                                                                                                       \
        c_arena arena = {NULL};                                                                                             \
        const type next = c_next_##name(&arena, value);                                                                     \
        const polyglue_status status = polyglue_submit(reply, &next, sizeof(next), details);                                \
        c_arena_clear(&arena);                                                                                              \
        return status;                                                                                                      \
    }                                                                                                                       \
                                                                                                                            \
    static polyglue_status echo_##name(void* cookie, type value, polyglue_reply* reply, polyglue_error_details** details) { \
        (void)cookie;                                                                                                       \
        return polyglue_submit(reply, &value, sizeof(value), details);                                                      \
    }

typedef const polyglue_bytes_view* c_note;

C_MODEL_OPERATIONS(counts, polyglue_list)
C_MODEL_OPERATIONS(names, polyglue_list)
C_MODEL_OPERATIONS(rows, polyglue_list)
C_MODEL_OPERATIONS(tags, polyglue_list)
C_MODEL_OPERATIONS(prices, polyglue_map)
C_MODEL_OPERATIONS(groups, polyglue_map)
C_MODEL_OPERATIONS(payment, pairs_payment)
C_MODEL_OPERATIONS(page, pairs_page_buyer)
C_MODEL_OPERATIONS(order, pairs_order)
C_MODEL_OPERATIONS(note, c_note)
C_MODEL_OPERATIONS(buyers, polyglue_list)
C_MODEL_OPERATIONS(outcome, polyglue_result)
C_MODEL_OPERATIONS(done, polyglue_result)
C_MODEL_OPERATIONS(pages, polyglue_result)

static polyglue_status reversed_orders(void* cookie, polyglue_list value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    c_arena arena = {NULL};
    const polyglue_list reversed = c_reversed_orders(&arena, value);
    const polyglue_status status = polyglue_submit(reply, &reversed, sizeof(reversed), details);
    c_arena_clear(&arena);
    return status;
}

static polyglue_status add_limit(void* cookie, int32_t value, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const int32_t sum = value + PAIRS_LIMIT;
    return polyglue_submit(reply, &sum, sizeof(sum), details);
}

polyglue_status c_host_model_partner(polyglue_token* partner) {
    static const pairs_model_partner_table table = {
        next_counts,
        next_names,
        next_rows,
        next_tags,
        next_prices,
        next_groups,
        next_payment,
        next_page,
        next_order,
        reversed_orders,
        add_limit,
        next_note,
        next_buyers,
        next_outcome,
        next_done,
        next_pages,
        echo_counts,
        echo_names,
        echo_rows,
        echo_tags,
        echo_prices,
        echo_groups,
        echo_payment,
        echo_page,
        echo_order,
        echo_note,
        echo_buyers,
        echo_outcome,
        echo_done,
        echo_pages,
    };
    return pairs_model_partner_implement(&table, NULL, NULL, NULL, partner, NULL);
}
