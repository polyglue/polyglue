#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "atlas.h"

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

static polyglue_status POLYGLUE_CALL compare(void* cookie, polyglue_bytes_view view) {
    const char* expected = cookie;
    return view.size == strlen(expected) && memcmp(view.data, expected, view.size) == 0 ? POLYGLUE_OK : POLYGLUE_PROVIDER_FAILED;
}

static polyglue_status POLYGLUE_CALL visit_rows(void* cookie, atlas_place place, uint8_t* result, polyglue_error_details** details) {
    (void)details;
    int32_t* rows = cookie;
    *rows = *rows * 10 + place.row;
    *result = 1;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL forget(void* cookie) {
    (void)cookie;
}

/* Each call passes two arguments of one type with distinct values, so a swapped order changes the result. */
int main(void) {
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    polyglue_token survey = POLYGLUE_TOKEN_INIT;
    CHECK(polyglue_runtime_context(&context, NULL) == POLYGLUE_OK);
    CHECK(atlas_survey_create(text("north"), &survey, NULL) == POLYGLUE_OK);

    int32_t located = 0;
    CHECK(atlas_survey_locate(survey, 3, 7, &located, NULL) == POLYGLUE_OK && located == 3007);

    polyglue_token named = POLYGLUE_TOKEN_INIT;
    CHECK(atlas_survey_name(survey, text("<"), text(">"), &named, NULL) == POLYGLUE_OK);
    CHECK(polyglue_value_read(named, POLYGLUE_VALUE_UTF8, compare, "<<north>>", NULL) == POLYGLUE_OK);
    polyglue_value_clear(&named);

    const atlas_place harbor = {text("harbor"), 2, 5, ATLAS_TERRAIN_WATER};
    const atlas_place ridge = {text("ridge"), 4, 1, ATLAS_TERRAIN_LAND};
    const atlas_optional_string note = {1, text("deep")};
    int64_t added = 0;
    CHECK(atlas_survey_add(survey, harbor, note, &added, NULL) == POLYGLUE_OK && added == 200504);
    const atlas_optional_string none = {0, text("")};
    CHECK(atlas_survey_add(survey, ridge, none, &added, NULL) == POLYGLUE_OK && added == 400099);

    atlas_list_place_owned water = {NULL, 0};
    CHECK(atlas_survey_places(survey, ATLAS_TERRAIN_WATER, 5, &water, NULL) == POLYGLUE_OK);
    CHECK(water.count == 1 && water.items[0].row == 2 && water.items[0].column == 5 && water.items[0].terrain == ATLAS_TERRAIN_WATER);
    CHECK(polyglue_value_read(water.items[0].name, POLYGLUE_VALUE_UTF8, compare, "harbor", NULL) == POLYGLUE_OK);
    atlas_list_place_owned_clear(&water);

    static const atlas_visit_table visitTable = {{POLYGLUE_ABI_VERSION, sizeof(atlas_visit_table)}, visit_rows};
    int32_t rows = 0;
    polyglue_token visitor = POLYGLUE_TOKEN_INIT;
    int32_t visited = 0;
    CHECK(atlas_visit_bind(context, &visitTable, &rows, forget, &visitor) == POLYGLUE_OK);
    CHECK(atlas_survey_visit(survey, visitor, 1, &visited, NULL) == POLYGLUE_OK && visited == 1 && rows == 2);
    CHECK(polyglue_provider_release(visitor, NULL) == POLYGLUE_OK);

    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    double distance = 0;
    CHECK(atlas_survey_distance(context, survey, harbor, ridge, &operation) == POLYGLUE_OK);
    CHECK(atlas_survey_distance_take(operation, &distance, NULL) == POLYGLUE_OK && fabs(distance - atan2(2.0, -4.0)) < 1e-12);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    int32_t tallied = 0;
    CHECK(atlas_survey_tally(survey, 1, 2, 3, &tallied, NULL) == POLYGLUE_OK && tallied == 123);

    polyglue_token marking = POLYGLUE_TOKEN_INIT;
    int32_t marked = 0;
    CHECK(atlas_survey_mark(4, 1, text("ab"), &marking) == POLYGLUE_OK);
    CHECK(atlas_survey_mark_take(marking, &marked, NULL) == POLYGLUE_OK && marked == 2041);
    CHECK(polyglue_async_operation_release(marking, NULL) == POLYGLUE_OK);

    CHECK(polyglue_provider_release(survey, NULL) == POLYGLUE_OK);
    puts("C signatures passed");
    return 0;
}
