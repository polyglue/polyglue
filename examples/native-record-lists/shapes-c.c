#include "shapes-c.h"

#include <drawing/canvas.h>
#include <polyglue/service.h>
#include <string.h>

/* Each check returns the number of its failures. */
static int check_totals(polyglue_token canvas) {
    const drawing_point points[] = {{1, 1}, {2, 2}};
    const uint64_t oversized = (UINT64_C(1) << 20) + 1;
    int64_t total = 0;
    int failures = drawing_canvas_total(canvas, (polyglue_list){points, 2}, &total, NULL) != POLYGLUE_OK || total != 6;
    failures += drawing_canvas_total(canvas, (polyglue_list){NULL, 1}, &total, NULL) != POLYGLUE_INVALID_ARGUMENT;
    failures += drawing_canvas_total(canvas, (polyglue_list){points, oversized}, &total, NULL) != POLYGLUE_RESOURCE_EXHAUSTED;
    failures += drawing_canvas_total(canvas, (polyglue_list){points, UINT64_MAX / sizeof(drawing_point) + 2}, &total, NULL) != POLYGLUE_RESOURCE_EXHAUSTED;
    return failures;
}

static int same_text(polyglue_bytes_view view, const char* expected) {
    return view.size == strlen(expected) && memcmp(view.data, expected, (size_t)view.size) == 0;
}

/* The canvas answers a tag named "bad" with invalid UTF-8, so the call fails after it converted the tags before it. */
static int check_tags(polyglue_token canvas) {
    drawing_tag tags[] = {{polyglue_text("ok"), 1}, {polyglue_text("fine"), 2}, {polyglue_text("later"), 4}};
    const polyglue_list input = {tags, 3};
    polyglue_list result;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (drawing_canvas_relabel(canvas, input, &result, &owner, NULL) != POLYGLUE_OK || result.count != 3) {
        return 1;
    }

    const drawing_tag* relabeled = result.items;
    int failures = !same_text(relabeled[0].label, "ok!") || relabeled[2].weight != 8;
    polyglue_value_clear(&owner);

    tags[2].label = polyglue_text("bad");
    failures += drawing_canvas_relabel(canvas, input, &result, &owner, NULL) != POLYGLUE_INVALID_DESCRIPTOR || !polyglue_value_is_empty(owner);
    return failures;
}

static int check_shapes(polyglue_token canvas) {
    const drawing_point points[] = {{1, 1}, {2, 3}};
    const drawing_tag tag = {polyglue_text("red"), 5};
    const drawing_shape star = {polyglue_text("star"), {points, 2}, {&tag, 1}};
    drawing_shape copy;
    polyglue_list shapes;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    if (drawing_canvas_echo(canvas, star, &copy, &owner, NULL) != POLYGLUE_OK || copy.points.count != 2 || copy.tags.count != 1) {
        return 1;
    }

    const drawing_tag* copiedTag = copy.tags.items;
    int failures = !same_text(copy.name, "star") || memcmp(copy.points.items, points, sizeof(points)) != 0 || !same_text(copiedTag->label, "red");
    polyglue_value_clear(&owner);

    if (drawing_canvas_shapes(canvas, 3, &shapes, &owner, NULL) != POLYGLUE_OK || shapes.count != 3) {
        return failures + 1;
    }

    const drawing_shape* last = (const drawing_shape*)shapes.items + 2;
    failures += !same_text(last->name, "shape2") || last->points.count != 2 || ((const drawing_point*)last->points.items)[1].y != 4;
    polyglue_value_clear(&owner);
    return failures;
}

int check_c_canvas_caller(void) {
    polyglue_token canvas = POLYGLUE_TOKEN_INIT;

    if (polyglue_service_get(polyglue_service("drawing.Canvas"), &canvas, NULL) != POLYGLUE_OK) {
        return 1;
    }

    int failures = check_totals(canvas) + check_tags(canvas) + check_shapes(canvas);
    failures += polyglue_provider_release(canvas, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}
