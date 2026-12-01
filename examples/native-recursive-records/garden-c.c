#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "polyglue-native.h"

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

static int32_t count_nodes(polyglue_garden_value_node node) {
    int32_t total = 1;

    for (uint64_t index = 0; index < node.children.count; ++index) {
        total += count_nodes(node.children.items[index]);
    }

    return total;
}

static int32_t count_owned(const polyglue_owned_polyglue_garden_value_node* node) {
    int32_t total = 1;

    for (uint64_t index = 0; index < node->children.count; ++index) {
        total += count_owned(&node->children.items[index]);
    }

    return total;
}

static polyglue_status POLYGLUE_CALL count(void* cookie, polyglue_garden_value_node node, int32_t* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    *result = count_nodes(node);
    return POLYGLUE_OK;
}

/* A node named "bad" comes back with invalid UTF-8 two levels down, so the copy fails after it has copied part of the tree. */
static polyglue_status POLYGLUE_CALL echo(void* cookie, polyglue_garden_value_node node, polyglue_submit_polyglue_garden_call_garden_echo submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    static const uint8_t invalid[] = {0xff};
    const polyglue_bytes_view broken = {invalid, 1};

    if (node.name.size != 3 || memcmp(node.name.data, "bad", 3) != 0) {
        return submit(result, node);
    }

    polyglue_garden_value_node leaf = {broken, {NULL, 0}};
    polyglue_garden_value_node branches[2] = {{text("fine"), {NULL, 0}}, {text("branch"), {&leaf, 1}}};
    const polyglue_garden_value_node tree = {node.name, {branches, 2}};
    return submit(result, tree);
}

static polyglue_status POLYGLUE_CALL plant(void* cookie, polyglue_garden_value_forest forest, polyglue_submit_polyglue_garden_call_garden_plant submit, void* result, polyglue_error_details** details) {
    (void)details;

    (void)cookie;
    return submit(result, forest);
}

static void POLYGLUE_CALL destroy(void* cookie) {
    (void)cookie;
}

int main(void) {
    const polyglue_garden_interface_garden_table table = {{POLYGLUE_ABI_VERSION, sizeof(table)}, count, echo, plant};
    polyglue_token context = {0};
    polyglue_token owner = {0};
    CHECK(polyglue_context_open(NULL, &context) == POLYGLUE_OK);
    CHECK(polyglue_garden_interface_garden_bind(context, &table, NULL, destroy, &owner) == POLYGLUE_OK);

    polyglue_garden_value_node leaves[2] = {{text("a"), {NULL, 0}}, {text("b"), {NULL, 0}}};
    polyglue_garden_value_node middle = {text("m"), {leaves, 2}};
    const polyglue_garden_value_node root = {text("r"), {&middle, 1}};
    int32_t total = 0;
    CHECK(polyglue_garden_call_garden_count(owner, root, &total, NULL) == POLYGLUE_OK && total == 4);

    polyglue_owned_polyglue_garden_value_node copy = {0};
    CHECK(polyglue_garden_call_garden_echo(owner, root, &copy, NULL) == POLYGLUE_OK);
    CHECK(count_owned(&copy) == 4 && copy.children.count == 1 && copy.children.items[0].children.count == 2);
    polyglue_owned_polyglue_garden_value_node_clear(&copy);
    CHECK(copy.children.items == NULL && copy.children.count == 0);

    const polyglue_garden_value_node bad = {text("bad"), {NULL, 0}};
    CHECK(polyglue_garden_call_garden_echo(owner, bad, &copy, NULL) == POLYGLUE_INVALID_DESCRIPTOR);
    CHECK(copy.children.items == NULL && copy.children.count == 0);

    const polyglue_garden_value_node missing = {text("x"), {NULL, 1}};
    CHECK(polyglue_garden_call_garden_count(owner, missing, &total, NULL) == POLYGLUE_INVALID_ARGUMENT);

    polyglue_garden_value_tree inner = {root, {NULL, 0}};
    polyglue_garden_value_forest grove = {{&inner, 1}};
    polyglue_garden_value_tree outer = {middle, {&grove, 1}};
    const polyglue_garden_value_forest forest = {{&outer, 1}};
    polyglue_owned_polyglue_garden_value_forest planted = {0};
    CHECK(polyglue_garden_call_garden_plant(owner, forest, &planted, NULL) == POLYGLUE_OK);
    CHECK(planted.trees.count == 1 && count_owned(&planted.trees.items[0].root) == 3);
    CHECK(planted.trees.items[0].groves.count == 1 && count_owned(&planted.trees.items[0].groves.items[0].trees.items[0].root) == 4);
    polyglue_owned_polyglue_garden_value_forest_clear(&planted);

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK);
    CHECK(polyglue_context_release(context) == POLYGLUE_OK);
    puts("C recursive records passed");
    return 0;
}
