#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "garden.h"

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static polyglue_bytes_view text(const char* value) {
    const polyglue_bytes_view view = {(const uint8_t*)value, strlen(value)};
    return view;
}

static int32_t count_branches(garden_branch branch) {
    int32_t total = 1;

    for (uint64_t index = 0; index < branch.children.count; ++index) {
        total += count_branches(branch.children.items[index]);
    }

    return total;
}

static int32_t count_owned(const garden_branch_owned* branch) {
    int32_t total = 1;

    for (uint64_t index = 0; index < branch->children.count; ++index) {
        total += count_owned(&branch->children.items[index]);
    }

    return total;
}

static polyglue_status POLYGLUE_CALL count(void* cookie, garden_branch branch, int32_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = count_branches(branch);
    return POLYGLUE_OK;
}

/* A branch named "bad" comes back with invalid UTF-8 two levels down, so the copy fails after it has copied part of the tree. */
static polyglue_status POLYGLUE_CALL graft(void* cookie, garden_branch branch, garden_garden_graft_submit submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    static const uint8_t invalid[] = {0xff};
    const polyglue_bytes_view broken = {invalid, 1};

    if (branch.name.size != 3 || memcmp(branch.name.data, "bad", 3) != 0) {
        return submit(result, branch);
    }

    garden_branch leaf = {broken, {NULL, 0}};
    garden_branch branches[2] = {{text("fine"), {NULL, 0}}, {text("branch"), {&leaf, 1}}};
    const garden_branch tree = {branch.name, {branches, 2}};
    return submit(result, tree);
}

static polyglue_status POLYGLUE_CALL plant(void* cookie, garden_forest forest, garden_garden_plant_submit submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(result, forest);
}

static polyglue_status POLYGLUE_CALL turn(void* cookie, garden_bed bed, garden_garden_turn_submit submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    const garden_corner corner = {{&bed, 1}};
    return submit(result, corner);
}

static polyglue_status POLYGLUE_CALL link_chain(void* cookie, garden_chain_int32 chain, garden_garden_link_submit submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    (void)chain;
    const garden_chain_string linked = {text("linked"), {NULL, 0}};
    return submit(result, linked);
}

static polyglue_status POLYGLUE_CALL annotate(void* cookie, garden_note note, garden_garden_annotate_submit submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(result, note);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

int main(void) {
    const garden_garden_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, count, graft, plant, turn, link_chain, annotate};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_context_open(NULL, &context, NULL) == POLYGLUE_OK);
    CHECK(garden_garden_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    garden_branch leaves[2] = {{text("a"), {NULL, 0}}, {text("b"), {NULL, 0}}};
    garden_branch middle = {text("m"), {leaves, 2}};
    const garden_branch root = {text("r"), {&middle, 1}};
    int32_t total = 0;
    CHECK(garden_garden_count(owner, root, &total, NULL) == POLYGLUE_OK && total == 4);

    garden_branch_owned copy = {0};
    CHECK(garden_garden_graft(owner, root, &copy, NULL) == POLYGLUE_OK);
    CHECK(count_owned(&copy) == 4 && copy.children.count == 1 && copy.children.items[0].children.count == 2);
    garden_branch_owned_clear(&copy);
    CHECK(copy.children.items == NULL && copy.children.count == 0);

    const garden_branch bad = {text("bad"), {NULL, 0}};
    CHECK(garden_garden_graft(owner, bad, &copy, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(copy.children.items == NULL && copy.children.count == 0);

    const garden_branch missing = {text("x"), {NULL, 1}};
    CHECK(garden_garden_count(owner, missing, &total, NULL) == POLYGLUE_INVALID_ARGUMENT);

    garden_tree inner = {root, {NULL, 0}};
    garden_forest grove = {{&inner, 1}};
    garden_tree outer = {middle, {&grove, 1}};
    const garden_forest forest = {{&outer, 1}};
    garden_forest_owned planted = {0};
    CHECK(garden_garden_plant(owner, forest, &planted, NULL) == POLYGLUE_OK);
    CHECK(planted.trees.count == 1 && count_owned(&planted.trees.items[0].root) == 3);
    CHECK(planted.trees.items[0].groves.count == 1 && count_owned(&planted.trees.items[0].groves.items[0].trees.items[0].root) == 4);
    garden_forest_owned_clear(&planted);

    garden_bed inside = {text("inside"), {{NULL, 0}}};
    const garden_bed bed = {text("bed"), {{&inside, 1}}};
    garden_corner_owned corner = {0};
    CHECK(garden_garden_turn(owner, bed, &corner, NULL) == POLYGLUE_OK);
    CHECK(corner.beds.count == 1 && corner.beds.items[0].corner.beds.count == 1);
    garden_corner_owned_clear(&corner);

    garden_note words[2] = {{.tag = 1, .payload.text = text("wet")}, {.tag = 0}};
    const garden_note parts = {.tag = 2, .payload.parts = {words, 2}};
    garden_note_owned noted = {0};
    CHECK(garden_garden_annotate(owner, parts, &noted, NULL) == POLYGLUE_OK);
    CHECK(noted.tag == 2 && noted.payload.parts.count == 2 && noted.payload.parts.items[0].tag == 1);
    garden_note_owned_clear(&noted);
    words[1].tag = 9;
    CHECK(garden_garden_annotate(owner, parts, &noted, NULL) == POLYGLUE_INVALID_ARGUMENT);

    CHECK(polyglue_provider_release(owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context, NULL) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context, NULL) == POLYGLUE_OK);
    puts("C recursive records passed");
    return 0;
}
