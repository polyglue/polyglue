#include "c-checks.h"
#include "c-host.h"
#include "c-model-equality.h"
#include "c-model-rules.h"

#define C_LARGE_COUNT 5000

/* Defines the check of one value: the partner must answer with the rule of the operation and must return the value unchanged. */
#define C_MODEL_CHECK(name, type, owned_type, clear)                                                  \
    static polyglue_status check_##name(const c_run* run, const char* id, type value) {               \
        c_arena arena = {NULL};                                                                       \
        const type expected = c_next_##name(&arena, value);                                           \
        owned_type answer;                                                                            \
        memset(&answer, 0, sizeof(answer));                                                           \
        polyglue_status status = pairs_model_partner_next_##name(run->partner, value, &answer, NULL); \
        const int next = status == POLYGLUE_OK && c_same_##name(&answer, expected);                   \
        clear(&answer);                                                                               \
        c_arena_clear(&arena);                                                                        \
                                                                                                      \
        if (!next) {                                                                                  \
            return fail(run, id[0] ? id : #name, "input-output", status);                             \
        }                                                                                             \
                                                                                                      \
        status = pairs_model_partner_echo_##name(run->partner, value, &answer, NULL);                 \
        const int echoed = status == POLYGLUE_OK && c_same_##name(&answer, value);                    \
        clear(&answer);                                                                               \
                                                                                                      \
        if (!echoed) {                                                                                \
            return fail(run, id[0] ? id : #name, "round-trip", status);                               \
        }                                                                                             \
                                                                                                      \
        status = passed(run, id, "input-output");                                                     \
        return status == POLYGLUE_OK ? passed(run, id, "round-trip") : status;                        \
    }

/* Returns from a check at the first failure. */
#define C_EXPECT(call)                                  \
    do {                                                \
        const polyglue_status expected_status = (call); \
        if (expected_status != POLYGLUE_OK) {           \
            return expected_status;                     \
        }                                               \
    } while (0)

C_MODEL_CHECK(counts, pairs_array_int32, polyglue_token, polyglue_value_clear)
C_MODEL_CHECK(names, pairs_list_string, polyglue_token, polyglue_value_clear)
C_MODEL_CHECK(rows, pairs_list_list_int32, pairs_list_list_int32_owned, pairs_list_list_int32_owned_clear)
C_MODEL_CHECK(tags, pairs_set_string, pairs_set_string_owned, pairs_set_string_owned_clear)
C_MODEL_CHECK(prices, pairs_map_6_string_int32, pairs_map_6_string_int32_owned, pairs_map_6_string_int32_owned_clear)
C_MODEL_CHECK(groups, pairs_map_6_string_list_int32, pairs_map_6_string_list_int32_owned, pairs_map_6_string_list_int32_owned_clear)
C_MODEL_CHECK(payment, pairs_payment, pairs_payment_owned, pairs_payment_owned_clear)
C_MODEL_CHECK(page, pairs_page_buyer, pairs_page_buyer_owned, pairs_page_buyer_owned_clear)
C_MODEL_CHECK(order, pairs_order, pairs_order_owned, pairs_order_owned_clear)
C_MODEL_CHECK(note, pairs_optional_string, pairs_optional_string_owned, pairs_optional_string_owned_clear)
C_MODEL_CHECK(buyers, pairs_list_optional_buyer, pairs_list_optional_buyer_owned, pairs_list_optional_buyer_owned_clear)
C_MODEL_CHECK(outcome, pairs_result_6_string_level, pairs_result_6_string_level_owned, pairs_result_6_string_level_owned_clear)
C_MODEL_CHECK(done, pairs_result_4_void_string, pairs_result_4_void_string_owned, pairs_result_4_void_string_owned_clear)
C_MODEL_CHECK(pages, pairs_result_10_page_buyer_string, pairs_result_10_page_buyer_string_owned, pairs_result_10_page_buyer_string_owned_clear)

static const int32_t c_row_first[] = {1, 2};
static const int32_t c_row_last[] = {3};
static const pairs_list_int32 c_rows[] = {{c_row_first, 2}, {NULL, 0}, {c_row_last, 1}};
static const pairs_list_list_int32 c_nested_rows = {c_rows, 3};

/* The values of the three orders. The large ones live in the arena of the run. */
typedef struct c_models {
    pairs_order plain;
    pairs_order full;
    pairs_order repeated;
} c_models;

static c_models c_build_models(c_arena* arena) {
    c_models models;
    memset(&models, 0, sizeof(models));

    pairs_buyer* buyers = (pairs_buyer*)c_arena_take(arena, 2, sizeof(*buyers));
    buyers[0].name = polyglue_error_text("Ana");
    buyers[0].level = PAIRS_LEVEL_LOW;
    buyers[1].name = polyglue_error_text("");
    buyers[1].level = PAIRS_LEVEL_HIGH;

    pairs_map_6_string_list_int32_entry* groups = (pairs_map_6_string_list_int32_entry*)c_arena_take(arena, 2, sizeof(*groups));
    groups[0].key = polyglue_error_text("first");
    groups[0].value = c_rows[0];
    groups[1].key = polyglue_error_text("none");

    models.plain.buyer = buyers[0];
    models.plain.rows = c_nested_rows;
    models.plain.groups.items = groups;
    models.plain.groups.count = 2;
    models.plain.payment = c_cash();
    c_order_defaults(&models.plain);

    int32_t* counts = (int32_t*)c_arena_take(arena, C_LARGE_COUNT, sizeof(*counts));
    polyglue_bytes_view* names = (polyglue_bytes_view*)c_arena_take(arena, C_LARGE_COUNT, sizeof(*names));

    for (int32_t index = 0; index < C_LARGE_COUNT; ++index) {
        char* name = (char*)c_arena_take(arena, 16, 1);
        snprintf(name, 16, "name %d", (int)index);
        counts[index] = index * -3;
        names[index] = polyglue_error_text(name);
    }

    models.full = models.plain;
    models.full.counts.data = counts;
    models.full.counts.count = C_LARGE_COUNT;
    models.full.names.elements = names;
    models.full.names.count = C_LARGE_COUNT;
    models.full.page.items.items = buyers;
    models.full.page.items.count = 2;
    models.full.page.next = 41;

    polyglue_bytes_view* words = (polyglue_bytes_view*)c_arena_take(arena, 5, sizeof(*words));
    words[0] = polyglue_error_text("a");
    words[1] = polyglue_error_text("b");
    words[2] = polyglue_error_text("a");
    words[3] = polyglue_error_text("new");
    words[4] = polyglue_error_text("old");

    pairs_map_6_string_int32_entry* prices = (pairs_map_6_string_int32_entry*)c_arena_take(arena, 3, sizeof(*prices));
    prices[0].key = polyglue_error_text("");
    prices[0].value = 1;
    prices[1].key = polyglue_error_text("a b");
    prices[1].value = -2;
    prices[2].key = polyglue_error_text("caf\xC3\xA9");
    prices[2].value = 3;

    models.repeated = models.plain;
    models.repeated.names.elements = words;
    models.repeated.names.count = 3;
    models.repeated.tags.items = words + 3;
    models.repeated.tags.count = 2;
    models.repeated.prices.items = prices;
    models.repeated.prices.count = 3;
    models.repeated.payment = c_card("paid");
    models.repeated.copies = 3;
    models.repeated.note = polyglue_error_text("");
    models.repeated.limit = -PAIRS_LIMIT;
    return models;
}

static polyglue_status verify_collections(const c_run* run, const c_models* models) {
    C_EXPECT(check_counts(run, "collections.array.empty", models->plain.counts));
    C_EXPECT(check_counts(run, "collections.array.large", models->full.counts));
    C_EXPECT(check_names(run, "collections.list.empty", models->plain.names));
    C_EXPECT(check_names(run, "collections.list.large", models->full.names));
    C_EXPECT(check_names(run, "collections.list.duplicates", models->repeated.names));
    C_EXPECT(check_rows(run, "collections.list.nested", models->plain.rows));
    C_EXPECT(check_tags(run, "collections.set.empty", models->plain.tags));
    C_EXPECT(check_tags(run, "collections.set.duplicates", models->repeated.tags));
    C_EXPECT(check_prices(run, "collections.map.empty", models->plain.prices));
    C_EXPECT(check_prices(run, "collections.map.keys", models->repeated.prices));
    return check_groups(run, "collections.map.nested", models->plain.groups);
}

static polyglue_status verify_named_types(const c_run* run, const c_models* models) {
    C_EXPECT(check_order(run, "named-types.record.defaults", models->plain));
    C_EXPECT(check_order(run, "named-types.record.nested", models->full));
    C_EXPECT(check_order(run, "", models->repeated));
    C_EXPECT(check_payment(run, "named-types.variant.payload-free", c_cash()));
    C_EXPECT(check_payment(run, "named-types.variant.payload", c_card("paid")));
    C_EXPECT(check_payment(run, "", c_card("blue")));
    C_EXPECT(check_page(run, "", models->plain.page));
    return check_page(run, "named-types.generic.instantiation", models->full.page);
}

static polyglue_status verify_constant(const c_run* run) {
    int32_t answer = 0;
    polyglue_status status = pairs_model_partner_add_limit(run->partner, 1, &answer, NULL);

    if (status != POLYGLUE_OK || answer != PAIRS_LIMIT + 1) {
        return fail(run, "named-types.constant.value", "input-output", status);
    }

    status = pairs_model_partner_add_limit(run->partner, -PAIRS_LIMIT, &answer, NULL);

    if (status != POLYGLUE_OK || answer != 0) {
        return fail(run, "named-types.constant.value", "round-trip", status);
    }

    C_EXPECT(passed(run, "named-types.constant.value", "input-output"));
    return passed(run, "named-types.constant.value", "round-trip");
}

/* The orders hold every collection and model as a field, and here they are the elements of a list. */
static polyglue_status verify_orders(const c_run* run, const c_models* models) {
    static const char* const ids[] = {"collections.array.empty", "collections.array.large", "collections.list.empty", "collections.list.large", "collections.list.duplicates", "collections.list.nested", "collections.set.empty", "collections.set.duplicates", "collections.map.empty", "collections.map.keys", "collections.map.nested", "named-types.record.nested", "named-types.record.defaults", "named-types.variant.payload", "named-types.variant.payload-free", "named-types.constant.value", "named-types.generic.instantiation"};
    const pairs_order items[] = {models->plain, models->full, models->repeated};
    const pairs_list_order orders = {items, C_COUNT(items)};
    pairs_list_order_owned answer;
    memset(&answer, 0, sizeof(answer));
    const polyglue_status status = pairs_model_partner_reversed_orders(run->partner, orders, &answer, NULL);
    int same = status == POLYGLUE_OK && answer.count == orders.count;

    for (uint64_t index = 0; same && index < orders.count; ++index) {
        same = c_same_order(&answer.items[index], items[orders.count - 1 - index]);
    }

    pairs_list_order_owned_clear(&answer);

    if (!same) {
        return fail(run, "orders", "record-and-collection", status);
    }

    for (size_t index = 0; index < C_COUNT(ids); ++index) {
        C_EXPECT(passed(run, ids[index], "record-and-collection"));
    }

    return POLYGLUE_OK;
}

static polyglue_status verify_optionals_and_results(const c_run* run, const c_models* models) {
    pairs_optional_buyer buyers[2];
    memset(buyers, 0, sizeof(buyers));
    buyers[1].present = 1;
    buyers[1].value = models->plain.buyer;
    const pairs_list_optional_buyer nested = {buyers, C_COUNT(buyers)};
    pairs_result_10_page_buyer_string pages;
    memset(&pages, 0, sizeof(pages));
    pages.initialized = 1;
    pages.tag = C_FAILURE;
    pages.payload.failure = polyglue_error_text("closed");
    C_EXPECT(check_note(run, "optional-result.optional.missing", c_note(NULL)));
    C_EXPECT(check_note(run, "", c_note("")));
    C_EXPECT(check_note(run, "optional-result.optional.present", c_note("found")));
    C_EXPECT(check_buyers(run, "optional-result.optional.nested", nested));
    C_EXPECT(check_outcome(run, "optional-result.result.success", c_fine()));
    C_EXPECT(check_outcome(run, "", c_refused(PAIRS_LEVEL_LOW)));
    C_EXPECT(check_outcome(run, "optional-result.result.error", c_refused(PAIRS_LEVEL_HIGH)));
    C_EXPECT(check_done(run, "", c_done("undone")));
    C_EXPECT(check_done(run, "optional-result.result.void-success", c_done(NULL)));
    C_EXPECT(check_pages(run, "", pages));
    pages.tag = C_SUCCESS;
    pages.payload.success = models->full.page;
    return check_pages(run, "optional-result.result.nested", pages);
}

static polyglue_status verify_models(const c_run* run, const c_models* models) {
    C_EXPECT(verify_collections(run, models));
    C_EXPECT(verify_named_types(run, models));
    C_EXPECT(verify_constant(run));
    C_EXPECT(verify_orders(run, models));
    return verify_optionals_and_results(run, models);
}

polyglue_status c_host_verify_models(polyglue_token partner, const char* provider, char* message, size_t size) {
    const c_run run = {partner, provider, message, size};
    c_arena arena = {NULL};
    const c_models models = c_build_models(&arena);
    const polyglue_status status = verify_models(&run, &models);
    c_arena_clear(&arena);
    return status;
}
