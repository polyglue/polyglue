#include "shapes-c.h"

#include "drawing.h"

int check_c_canvas_caller(void) {
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(drawing_canvas_service_key(), &owner, NULL) != POLYGLUE_OK) {
        return 1;
    }

    drawing_point points[2] = {{1, 1}, {2, 2}};
    const drawing_list_point valid = {points, 2};
    const drawing_list_point invalid = {NULL, 1};
    const drawing_list_point oversized = {points, POLYGLUE_DEFAULT_MAX_CONTAINER_ELEMENTS + 1};
    const drawing_list_point wrapping = {points, UINT64_MAX / sizeof(drawing_point) + 2};
    int64_t total = 0;
    int failures = 0;
    failures += drawing_canvas_total(owner, valid, &total, NULL) != POLYGLUE_OK || total != 6;
    failures += drawing_canvas_total(owner, invalid, &total, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += drawing_canvas_total(owner, oversized, &total, NULL) != POLYGLUE_RESOURCE_EXHAUSTED;
    failures += drawing_canvas_total(owner, wrapping, &total, NULL) != POLYGLUE_RESOURCE_EXHAUSTED;
    failures += polyglue_provider_release(owner, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}
