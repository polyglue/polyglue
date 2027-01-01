#include <atlas/place.h>
#include <atlas/survey.h>
#include <atlas/terrain.h>
#include <atlas/visit.h>
#include <math.h>
#include <polyglue/async.h>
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

static polyglue_status visit_rows(void* cookie, atlas_place place, polyglue_reply* reply, polyglue_error_details** details) {
    int32_t* rows = cookie;
    *rows = *rows * 10 + place.row;
    const uint8_t goesOn = 1;
    return polyglue_submit(reply, &goesOn, sizeof(goesOn), details);
}

static int same(polyglue_bytes_view view, const char* expected) {
    return view.size == strlen(expected) && memcmp(view.data, expected, (size_t)view.size) == 0;
}

/* Each call passes two arguments of one type with distinct values, so a swapped order changes the result. */
int main(void) {
    atlas_survey_ref survey = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(atlas_survey_create(polyglue_text("north"), &survey, NULL) == POLYGLUE_OK);

    int32_t located = 0;
    CHECK(atlas_survey_locate(survey, 3, 7, &located, NULL) == POLYGLUE_OK && located == 3007);

    polyglue_bytes_view named;
    CHECK(atlas_survey_name(survey, polyglue_text("<"), polyglue_text(">"), &named, &owner, NULL) == POLYGLUE_OK && same(named, "<<north>>"));
    polyglue_value_clear(&owner);

    const atlas_place harbor = {polyglue_text("harbor"), 2, 5, ATLAS_TERRAIN_WATER};
    const atlas_place ridge = {polyglue_text("ridge"), 4, 1, ATLAS_TERRAIN_LAND};
    const polyglue_bytes_view note = polyglue_text("deep");
    int64_t added = 0;
    CHECK(atlas_survey_add(survey, harbor, &note, &added, NULL) == POLYGLUE_OK && added == 200504);
    CHECK(atlas_survey_add(survey, ridge, NULL, &added, NULL) == POLYGLUE_OK && added == 400099);

    polyglue_list water;
    CHECK(atlas_survey_places(survey, ATLAS_TERRAIN_WATER, 5, &water, &owner, NULL) == POLYGLUE_OK && water.count == 1);
    const atlas_place* found = water.items;
    CHECK(found->row == 2 && found->column == 5 && found->terrain == ATLAS_TERRAIN_WATER && same(found->name, "harbor"));
    polyglue_value_clear(&owner);

    int32_t rows = 0;
    int32_t visited = 0;
    atlas_visit_ref visitor = POLYGLUE_TOKEN_INIT;
    CHECK(atlas_visit_implement(visit_rows, &rows, NULL, NULL, &visitor, NULL) == POLYGLUE_OK);
    CHECK(atlas_survey_visit(survey, visitor, 1, &visited, NULL) == POLYGLUE_OK && visited == 1 && rows == 2);
    CHECK(polyglue_provider_release(visitor, NULL) == POLYGLUE_OK);

    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    double distance = 0;
    CHECK(atlas_survey_distance(survey, harbor, ridge, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(operation, &distance, sizeof(distance), NULL, NULL) == POLYGLUE_OK && fabs(distance - atan2(2.0, -4.0)) < 1e-12);
    CHECK(polyglue_async_operation_release(operation, NULL) == POLYGLUE_OK);

    int32_t tallied = 0;
    CHECK(atlas_survey_tally(survey, 1, 2, 3, &tallied, NULL) == POLYGLUE_OK && tallied == 123);

    polyglue_token marking = POLYGLUE_TOKEN_INIT;
    int32_t marked = 0;
    CHECK(atlas_survey_mark(4, 1, polyglue_text("ab"), &marking, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_take(marking, &marked, sizeof(marked), NULL, NULL) == POLYGLUE_OK && marked == 2041);
    CHECK(polyglue_async_operation_release(marking, NULL) == POLYGLUE_OK);

    CHECK(polyglue_provider_release(survey, NULL) == POLYGLUE_OK);
    puts("C signatures passed");
    return 0;
}
