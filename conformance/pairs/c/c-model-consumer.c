#include <pairs/buyer.h>
#include <pairs/constants.h>
#include <pairs/level.h>
#include <pairs/model-partner.h>
#include <pairs/order.h>
#include <pairs/page-buyer.h>
#include <pairs/payment.h>

#include "c-checks.h"
#include "c-host.h"
#include "c-model-equality.h"
#include "c-model-rules.h"

#define C_LARGE_COUNT 5000

/* Defines the check of one value: the partner must answer with the rule of the operation and must return the value unchanged. */
#define C_MODEL_CHECK(name, type)                                                                             \
    static polyglue_status check_##name(const c_run* run, const char* id, type value) {                       \
        c_arena arena = {NULL};                                                                               \
        const type expected = c_next_##name(&arena, value);                                                   \
        type answer;                                                                                          \
        polyglue_token owner = POLYGLUE_TOKEN_INIT;                                                           \
        polyglue_status status = pairs_model_partner_next_##name(run->partner, value, &answer, &owner, NULL); \
        const int next = status == POLYGLUE_OK && c_same_##name(answer, expected);                            \
        polyglue_value_clear(&owner);                                                                         \
        c_arena_clear(&arena);                                                                                \
                                                                                                              \
        if (!next) {                                                                                          \
            return fail(run, id[0] ? id : #name, "input-output", status);                                     \
        }                                                                                                     \
                                                                                                              \
        status = pairs_model_partner_echo_##name(run->partner, value, &answer, &owner, NULL);                 \
        const int echoed = status == POLYGLUE_OK && c_same_##name(answer, value);                             \
        polyglue_value_clear(&owner);                                                                         \
                                                                                                              \
        if (!echoed) {                                                                                        \
            return fail(run, id[0] ? id : #name, "round-trip", status);                                       \
        }                                                                                                     \
                                                                                                              \
        status = passed(run, id, "input-output");                                                             \
        return status == POLYGLUE_OK ? passed(run, id, "round-trip") : status;                                \
    }

typedef const polyglue_bytes_view* c_note;

C_MODEL_CHECK(counts, polyglue_list)
C_MODEL_CHECK(names, polyglue_list)
C_MODEL_CHECK(rows, polyglue_list)
C_MODEL_CHECK(tags, polyglue_list)
C_MODEL_CHECK(prices, polyglue_map)
C_MODEL_CHECK(groups, polyglue_map)
C_MODEL_CHECK(payment, pairs_payment)
C_MODEL_CHECK(page, pairs_page_buyer)
C_MODEL_CHECK(order, pairs_order)
C_MODEL_CHECK(note, c_note)
C_MODEL_CHECK(buyers, polyglue_list)
C_MODEL_CHECK(outcome, polyglue_result)
C_MODEL_CHECK(done, polyglue_result)
C_MODEL_CHECK(pages, polyglue_result)

static const int32_t c_row_first[] = {1, 2};
static const int32_t c_row_last[] = {3};
static const polyglue_list c_rows[] = {{c_row_first, 2}, {NULL, 0}, {c_row_last, 1}};
static const polyglue_list c_group_values[] = {{c_row_first, 2}, {NULL, 0}};
static const int32_t c_price_values[] = {1, -2, 3};

/* Copies words into the arena of the run. */
static const polyglue_bytes_view* c_words(c_arena* arena, const char* const* words, size_t count) {
    polyglue_bytes_view* const views = (polyglue_bytes_view*)c_arena_take(arena, count, sizeof(*views));

    for (size_t index = 0; index < count; ++index) {
        views[index] = polyglue_text(words[index]);
    }

    return views;
}

/* The values of the three orders. The large ones live in the arena of the run. */
typedef struct c_models {
    pairs_order plain;
    pairs_order full;
    pairs_order repeated;
} c_models;

static c_models c_build_models(c_arena* arena) {
    static const char* const groups[] = {"first", "none"};
    static const char* const names[] = {"a", "b", "a"};
    static const char* const tags[] = {"new", "old"};
    static const char* const prices[] = {"", "a b", "caf\xC3\xA9"};
    c_models models;
    memset(&models, 0, sizeof(models));

    pairs_buyer* const buyers = (pairs_buyer*)c_arena_take(arena, 2, sizeof(*buyers));
    buyers[0] = (pairs_buyer){polyglue_text("Ana"), PAIRS_LEVEL_LOW};
    buyers[1] = (pairs_buyer){polyglue_text(""), PAIRS_LEVEL_HIGH};

    models.plain.buyer = buyers[0];
    models.plain.rows = (polyglue_list){c_rows, C_COUNT(c_rows)};
    models.plain.groups = (polyglue_map){c_words(arena, groups, C_COUNT(groups)), c_group_values, C_COUNT(groups)};
    models.plain.payment = c_cash();
    c_order_defaults(&models.plain);

    int32_t* const largeCounts = (int32_t*)c_arena_take(arena, C_LARGE_COUNT, sizeof(*largeCounts));
    polyglue_bytes_view* const largeNames = (polyglue_bytes_view*)c_arena_take(arena, C_LARGE_COUNT, sizeof(*largeNames));

    for (int32_t index = 0; index < C_LARGE_COUNT; ++index) {
        char* const name = (char*)c_arena_take(arena, 16, 1);
        snprintf(name, 16, "name %d", (int)index);
        largeCounts[index] = index * -3;
        largeNames[index] = polyglue_text(name);
    }

    models.full = models.plain;
    models.full.counts = (polyglue_list){largeCounts, C_LARGE_COUNT};
    models.full.names = (polyglue_list){largeNames, C_LARGE_COUNT};
    models.full.page = (pairs_page_buyer){{buyers, 2}, 41};

    models.repeated = models.plain;
    models.repeated.names = (polyglue_list){c_words(arena, names, C_COUNT(names)), C_COUNT(names)};
    models.repeated.tags = (polyglue_list){c_words(arena, tags, C_COUNT(tags)), C_COUNT(tags)};
    models.repeated.prices = (polyglue_map){c_words(arena, prices, C_COUNT(prices)), c_price_values, C_COUNT(prices)};
    models.repeated.payment = c_card(arena, "paid");
    models.repeated.copies = 3;
    models.repeated.note = polyglue_text("");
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

static polyglue_status verify_named_types(const c_run* run, c_arena* arena, const c_models* models) {
    C_EXPECT(check_order(run, "named-types.record.defaults", models->plain));
    C_EXPECT(check_order(run, "named-types.record.nested", models->full));
    C_EXPECT(check_order(run, "", models->repeated));
    C_EXPECT(check_payment(run, "named-types.variant.payload-free", c_cash()));
    C_EXPECT(check_payment(run, "named-types.variant.payload", c_card(arena, "paid")));
    C_EXPECT(check_payment(run, "", c_card(arena, "blue")));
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
    const polyglue_list orders = {items, C_COUNT(items)};
    polyglue_list answer = {NULL, 0};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    const polyglue_status status = pairs_model_partner_reversed_orders(run->partner, orders, &answer, &owner, NULL);
    int same = status == POLYGLUE_OK && answer.count == orders.count;

    for (uint64_t index = 0; same && index < orders.count; ++index) {
        same = c_same_order(((const pairs_order*)answer.items)[index], items[orders.count - 1 - index]);
    }

    polyglue_value_clear(&owner);

    if (!same) {
        return fail(run, "orders", "record-and-collection", status);
    }

    for (size_t index = 0; index < C_COUNT(ids); ++index) {
        C_EXPECT(passed(run, ids[index], "record-and-collection"));
    }

    return POLYGLUE_OK;
}

static polyglue_status verify_optionals_and_results(const c_run* run, c_arena* arena, const c_models* models) {
    const pairs_buyer* const buyers[] = {NULL, &models->plain.buyer};
    C_EXPECT(check_note(run, "optional-result.optional.missing", NULL));
    C_EXPECT(check_note(run, "", c_text_in(arena, "")));
    C_EXPECT(check_note(run, "optional-result.optional.present", c_text_in(arena, "found")));
    C_EXPECT(check_buyers(run, "optional-result.optional.nested", (polyglue_list){buyers, C_COUNT(buyers)}));
    C_EXPECT(check_outcome(run, "optional-result.result.success", c_fine(arena)));
    C_EXPECT(check_outcome(run, "", c_refused(arena, PAIRS_LEVEL_LOW)));
    C_EXPECT(check_outcome(run, "optional-result.result.error", c_refused(arena, PAIRS_LEVEL_HIGH)));
    C_EXPECT(check_done(run, "", c_text_error(arena, "undone")));
    C_EXPECT(check_done(run, "optional-result.result.void-success", c_done()));
    C_EXPECT(check_pages(run, "", c_text_error(arena, "closed")));
    return check_pages(run, "optional-result.result.nested", (polyglue_result){0, &models->full.page});
}

static polyglue_status verify_models(const c_run* run, c_arena* arena, const c_models* models) {
    C_EXPECT(verify_collections(run, models));
    C_EXPECT(verify_named_types(run, arena, models));
    C_EXPECT(verify_constant(run));
    C_EXPECT(verify_orders(run, models));
    return verify_optionals_and_results(run, arena, models);
}

polyglue_status c_host_verify_models(polyglue_token partner, const char* provider, char* message, size_t size) {
    const c_run run = {partner, provider, message, size};
    c_arena arena = {NULL};
    const c_models models = c_build_models(&arena);
    const polyglue_status status = verify_models(&run, &arena, &models);
    c_arena_clear(&arena);
    return status;
}
