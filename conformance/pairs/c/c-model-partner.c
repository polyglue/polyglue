#include "c-host.h"
#include "c-model-rules.h"

/* Defines the next and echo operations of a value with a rule. */
#define C_MODEL_OPERATIONS(name, type)                                                                                                                                                  \
    static polyglue_status POLYGLUE_CALL next_##name(void* cookie, type value, pairs_model_partner_next_##name##_submit submit, void* resultCookie, polyglue_error_details** details) { \
        (void)cookie;                                                                                                                                                                   \
        (void)details;                                                                                                                                                                  \
        c_arena arena = {NULL};                                                                                                                                                         \
        const polyglue_status status = submit(resultCookie, c_next_##name(&arena, value));                                                                                              \
        c_arena_clear(&arena);                                                                                                                                                          \
        return status;                                                                                                                                                                  \
    }                                                                                                                                                                                   \
    static polyglue_status POLYGLUE_CALL echo_##name(void* cookie, type value, pairs_model_partner_echo_##name##_submit submit, void* resultCookie, polyglue_error_details** details) { \
        (void)cookie;                                                                                                                                                                   \
        (void)details;                                                                                                                                                                  \
        return submit(resultCookie, value);                                                                                                                                             \
    }

C_MODEL_OPERATIONS(counts, pairs_array_int32)
C_MODEL_OPERATIONS(names, pairs_list_string)
C_MODEL_OPERATIONS(rows, pairs_list_list_int32)
C_MODEL_OPERATIONS(tags, pairs_set_string)
C_MODEL_OPERATIONS(prices, pairs_map_6_string_int32)
C_MODEL_OPERATIONS(groups, pairs_map_6_string_list_int32)
C_MODEL_OPERATIONS(payment, pairs_payment)
C_MODEL_OPERATIONS(page, pairs_page_buyer)
C_MODEL_OPERATIONS(order, pairs_order)
C_MODEL_OPERATIONS(note, pairs_optional_string)
C_MODEL_OPERATIONS(buyers, pairs_list_optional_buyer)
C_MODEL_OPERATIONS(outcome, pairs_result_6_string_level)
C_MODEL_OPERATIONS(done, pairs_result_4_void_string)
C_MODEL_OPERATIONS(pages, pairs_result_10_page_buyer_string)

static polyglue_status POLYGLUE_CALL reversed_orders(void* cookie, pairs_list_order value, pairs_model_partner_reversed_orders_submit submit, void* resultCookie, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    c_arena arena = {NULL};
    const polyglue_status status = submit(resultCookie, c_reversed_orders(&arena, value));
    c_arena_clear(&arena);
    return status;
}

static polyglue_status POLYGLUE_CALL add_limit(void* cookie, int32_t value, int32_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)details;
    *result = value + PAIRS_LIMIT;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

polyglue_status c_host_model_partner(polyglue_token* partner) {
    static const pairs_model_partner_table table = {
        {POLYGLUE_ABI_VERSION, sizeof(pairs_model_partner_table)},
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
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = polyglue_runtime_context(&context, NULL);
    return status == POLYGLUE_OK ? pairs_model_partner_bind(context, &table, NULL, destroy, partner) : status;
}
