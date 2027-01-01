#include <garden/garden.h>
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

static int same_text(polyglue_bytes_view view, const char* expected) {
    return view.size == strlen(expected) && memcmp(view.data, expected, (size_t)view.size) == 0;
}

static int32_t count_branches(garden_branch branch) {
    const garden_branch* children = branch.children.items;
    int32_t total = 1;

    for (uint64_t index = 0; index < branch.children.count; ++index) {
        total += count_branches(children[index]);
    }

    return total;
}

static polyglue_status count(void* cookie, garden_branch branch, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const int32_t total = count_branches(branch);
    return polyglue_submit(reply, &total, sizeof(total), details);
}

/* A branch named "bad" comes back with invalid UTF-8 two levels down, so the copy fails after it has copied part of the tree. */
static polyglue_status graft(void* cookie, garden_branch branch, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;

    if (!same_text(branch.name, "bad")) {
        return polyglue_submit(reply, &branch, sizeof(branch), details);
    }

    const garden_branch leaf = {polyglue_text("\xff"), {NULL, 0}};
    const garden_branch branches[] = {{polyglue_text("fine"), {NULL, 0}}, {polyglue_text("branch"), {&leaf, 1}}};
    const garden_branch tree = {branch.name, {branches, 2}};
    return polyglue_submit(reply, &tree, sizeof(tree), details);
}

static polyglue_status plant(void* cookie, garden_forest forest, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &forest, sizeof(forest), details);
}

static polyglue_status turn(void* cookie, garden_bed bed, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const garden_corner corner = {{&bed, 1}};
    return polyglue_submit(reply, &corner, sizeof(corner), details);
}

/* The linked chain has as many texts as the chain has numbers after its first one. */
static polyglue_status link_chain(void* cookie, garden_chain_int32 chain, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const garden_chain_string next[] = {{polyglue_text("next"), {NULL, 0}}, {polyglue_text("last"), {NULL, 0}}};

    if (chain.next.count > 2) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("The chain has too many links"), details);
    }

    const garden_chain_string linked = {polyglue_text("linked"), {next, chain.next.count}};
    return polyglue_submit(reply, &linked, sizeof(linked), details);
}

static polyglue_status annotate(void* cookie, garden_note note, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    return polyglue_submit(reply, &note, sizeof(note), details);
}

static void check_branches(polyglue_token garden, garden_branch root) {
    int32_t total = 0;
    CHECK(garden_count(garden, root, &total, NULL) == POLYGLUE_OK && total == 4);

    garden_branch copy;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(garden_graft(garden, root, &copy, &owner, NULL) == POLYGLUE_OK);
    CHECK(count_branches(copy) == 4 && copy.children.count == 1 && ((const garden_branch*)copy.children.items)->children.count == 2);
    polyglue_value_clear(&owner);

    const garden_branch bad = {polyglue_text("bad"), {NULL, 0}};
    CHECK(garden_graft(garden, bad, &copy, &owner, NULL) == POLYGLUE_INVALID_DESCRIPTOR && polyglue_value_is_empty(owner));

    const garden_branch missing = {polyglue_text("x"), {NULL, 1}};
    CHECK(garden_count(garden, missing, &total, NULL) == POLYGLUE_INVALID_ARGUMENT);
}

/* A forest holds trees whose groves are forests, so the two records list each other. */
static void check_forest(polyglue_token garden, garden_branch root) {
    const garden_branch* middle = root.children.items;
    const garden_tree inner = {root, {NULL, 0}};
    const garden_forest grove = {{&inner, 1}};
    const garden_tree outer = {*middle, {&grove, 1}};
    garden_forest planted;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(garden_plant(garden, (garden_forest){{&outer, 1}}, &planted, &owner, NULL) == POLYGLUE_OK && planted.trees.count == 1);
    const garden_tree* tree = planted.trees.items;
    CHECK(count_branches(tree->root) == 3 && tree->groves.count == 1);
    const garden_forest* plantedGrove = tree->groves.items;
    CHECK(plantedGrove->trees.count == 1 && count_branches(((const garden_tree*)plantedGrove->trees.items)->root) == 4);
    polyglue_value_clear(&owner);

    const garden_bed inside = {polyglue_text("inside"), {{NULL, 0}}};
    garden_corner corner;
    CHECK(garden_turn(garden, (garden_bed){polyglue_text("bed"), {{&inside, 1}}}, &corner, &owner, NULL) == POLYGLUE_OK && corner.beds.count == 1);
    const garden_bed* bed = corner.beds.items;
    CHECK(same_text(bed->label, "bed") && bed->corner.beds.count == 1);
    polyglue_value_clear(&owner);
}

static void check_chain(polyglue_token garden) {
    const garden_chain_int32 next = {2, {NULL, 0}};
    garden_chain_string linked;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(garden_link(garden, (garden_chain_int32){1, {&next, 1}}, &linked, &owner, NULL) == POLYGLUE_OK);
    CHECK(same_text(linked.value, "linked") && linked.next.count == 1 && same_text(((const garden_chain_string*)linked.next.items)->value, "next"));
    polyglue_value_clear(&owner);
}

static void check_notes(polyglue_token garden) {
    const polyglue_bytes_view wet = polyglue_text("wet");
    garden_note words[] = {{GARDEN_NOTE_TEXT, &wet}, {GARDEN_NOTE_EMPTY, NULL}};
    const polyglue_list parts = {words, 2};
    const garden_note input = {GARDEN_NOTE_PARTS, &parts};
    garden_note noted;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(garden_annotate(garden, input, &noted, &owner, NULL) == POLYGLUE_OK && noted.tag == GARDEN_NOTE_PARTS);
    const polyglue_list* notedParts = noted.value;
    const garden_note* notedWords = notedParts->items;
    CHECK(notedParts->count == 2 && notedWords[0].tag == GARDEN_NOTE_TEXT && same_text(*(const polyglue_bytes_view*)notedWords[0].value, "wet") && notedWords[1].tag == GARDEN_NOTE_EMPTY);
    polyglue_value_clear(&owner);

    const garden_chain_note chain = {words[0], {NULL, 0}};
    const polyglue_list chains = {&chain, 1};
    CHECK(garden_annotate(garden, (garden_note){GARDEN_NOTE_LINKED, &chains}, &noted, &owner, NULL) == POLYGLUE_OK && noted.tag == GARDEN_NOTE_LINKED);
    CHECK(((const garden_chain_note*)((const polyglue_list*)noted.value)->items)->value.tag == GARDEN_NOTE_TEXT);
    polyglue_value_clear(&owner);

    words[1].tag = 9;
    CHECK(garden_annotate(garden, input, &noted, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT && polyglue_value_is_empty(owner));
}

/* Records that list themselves, directly and through other records, cross in both directions. */
int main(void) {
    static const garden_table table = {count, graft, plant, turn, link_chain, annotate};
    const garden_branch leaves[] = {{polyglue_text("a"), {NULL, 0}}, {polyglue_text("b"), {NULL, 0}}};
    const garden_branch middle = {polyglue_text("m"), {leaves, 2}};
    const garden_branch root = {polyglue_text("r"), {&middle, 1}};
    polyglue_token garden = POLYGLUE_TOKEN_INIT;
    CHECK(garden_implement(&table, NULL, NULL, NULL, &garden, NULL) == POLYGLUE_OK);

    check_branches(garden, root);
    check_forest(garden, root);
    check_chain(garden);
    check_notes(garden);

    CHECK(polyglue_provider_release(garden, NULL) == POLYGLUE_OK);
    puts("C recursive records passed");
    return 0;
}
