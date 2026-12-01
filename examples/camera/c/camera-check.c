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

#define MAX_FRAME 256
#define PADDING 0xEE

typedef struct Fixture {
    const char* name;
    polyglue_camera_value_frame_layout layout;
    uint8_t pixels[MAX_FRAME];
    size_t size;
} Fixture;

typedef struct Copies {
    uint64_t count;
    uint64_t bytes;
} Copies;

typedef struct Frame {
    uint8_t data[MAX_FRAME];
    size_t size;
} Frame;

static size_t bytes_per_pixel(polyglue_camera_enum_pixel_format format) {
    return format == POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_RGB_8 ? 3 : 4;
}

/* Builds a frame whose pixels follow a fixed pattern, with every padding byte set to PADDING so a change to it is visible. */
static Fixture fixture_of(const char* name, int32_t width, int32_t height, int32_t stride, polyglue_camera_enum_pixel_format format) {
    Fixture fixture = {name, {width, height, stride, format}, {0}, 0};
    const size_t bytes = bytes_per_pixel(format);
    fixture.size = (size_t)stride * (size_t)(height - 1) + (size_t)width * bytes;
    CHECK(fixture.size <= MAX_FRAME);
    memset(fixture.pixels, PADDING, fixture.size);

    for (int32_t row = 0; row < height; ++row) {
        for (int32_t column = 0; column < width; ++column) {
            uint8_t* pixel = fixture.pixels + (size_t)row * (size_t)stride + (size_t)column * bytes;

            for (size_t channel = 0; channel < bytes; ++channel) {
                pixel[channel] = (uint8_t)(row * 61 + column * 37 + (int32_t)channel * 89 + 13);
            }
        }
    }

    return fixture;
}

/* An independent reference conversion that the provider's output must match byte for byte. */
static void expected_of(const Fixture* fixture, uint8_t* output) {
    const size_t bytes = bytes_per_pixel(fixture->layout.format);
    const int bgra = fixture->layout.format == POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_BGRA_8;
    memcpy(output, fixture->pixels, fixture->size);

    for (int32_t row = 0; row < fixture->layout.height; ++row) {
        for (int32_t column = 0; column < fixture->layout.width; ++column) {
            uint8_t* pixel = output + (size_t)row * (size_t)fixture->layout.stride + (size_t)column * bytes;
            const unsigned red = bgra ? pixel[2] : pixel[0];
            const unsigned blue = bgra ? pixel[0] : pixel[2];
            const uint8_t gray = (uint8_t)((77 * red + 150 * pixel[1] + 29 * blue + 128) >> 8);
            pixel[0] = gray;
            pixel[1] = gray;
            pixel[2] = gray;
        }
    }
}

static Copies copies_now(void) {
    Copies copies = {0, 0};
    polyglue_data_copy_count(&copies.count, &copies.bytes);
    return copies;
}

static polyglue_status POLYGLUE_CALL read_frame(void* cookie, polyglue_bytes_view view) {
    Frame* frame = cookie;

    if (view.size > sizeof(frame->data)) {
        return POLYGLUE_RESOURCE_EXHAUSTED;
    }

    memcpy(frame->data, view.data, (size_t)view.size);
    frame->size = (size_t)view.size;
    return POLYGLUE_OK;
}

static Frame frame_of(polyglue_token data) {
    Frame frame = {{0}, 0};
    CHECK(polyglue_data_read(data, read_frame, &frame) == POLYGLUE_OK);
    return frame;
}

/* Converts the fixture through all three operations and checks the exact bytes and the exact number of copies each one makes. */
static void check_fixture(polyglue_token processor, polyglue_token context, const Fixture* fixture) {
    uint8_t expected[MAX_FRAME];
    uint8_t original[MAX_FRAME];
    expected_of(fixture, expected);
    memcpy(original, fixture->pixels, fixture->size);
    const polyglue_bytes_view input = {fixture->pixels, fixture->size};

    uint8_t mutablePixels[MAX_FRAME];
    memcpy(mutablePixels, fixture->pixels, fixture->size);
    Copies before = copies_now();
    CHECK(polyglue_camera_call_image_processor_process_in_place(processor, fixture->layout, (polyglue_mutable_bytes_view){mutablePixels, fixture->size}, NULL) == POLYGLUE_OK);
    Copies after = copies_now();
    CHECK(memcmp(mutablePixels, expected, fixture->size) == 0);
    CHECK(after.count == before.count && after.bytes == before.bytes);

    polyglue_token processed = {0};
    before = copies_now();
    CHECK(polyglue_camera_call_image_processor_process(processor, fixture->layout, input, &processed, NULL) == POLYGLUE_OK);
    after = copies_now();
    Frame frame = frame_of(processed);
    CHECK(frame.size == fixture->size && memcmp(frame.data, expected, fixture->size) == 0);
    CHECK(after.count == before.count + 1 && after.bytes == before.bytes + fixture->size);
    CHECK(memcmp(fixture->pixels, original, fixture->size) == 0);
    CHECK(polyglue_data_release(processed) == POLYGLUE_OK);

    polyglue_token source = {0};
    CHECK(polyglue_data_copy(context, input, &source) == POLYGLUE_OK);
    const polyglue_camera_value_camera_frame captured = {fixture->layout, 1764547200123456, source};
    polyglue_owned_polyglue_camera_value_camera_frame gray = {{0, 0, 0, 0}, 0, {0}};
    before = copies_now();
    CHECK(polyglue_camera_call_image_processor_grayscale(processor, captured, &gray, NULL) == POLYGLUE_OK);
    after = copies_now();
    frame = frame_of(gray.data);
    CHECK(memcmp(frame.data, expected, fixture->size) == 0 && memcmp(frame_of(source).data, original, fixture->size) == 0);
    CHECK(gray.capturedAt == captured.capturedAt && memcmp(&gray.layout, &captured.layout, sizeof(gray.layout)) == 0);
    CHECK(after.count == before.count + 1 && after.bytes == before.bytes + fixture->size);
    polyglue_owned_polyglue_camera_value_camera_frame_clear(&gray);
    CHECK(polyglue_data_release(source) == POLYGLUE_OK);
    printf("%s matches the reference with 0, 1 and 1 copies\n", fixture->name);
}

static void check_known_pixels(polyglue_token processor) {
    uint8_t pixels[] = {255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 10, 20, 30};
    const uint8_t expected[] = {77, 77, 77, 149, 149, 149, 29, 29, 29, 255, 255, 255, 0, 0, 0, 18, 18, 18};
    const polyglue_camera_value_frame_layout layout = {6, 1, 18, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_RGB_8};
    CHECK(polyglue_camera_call_image_processor_process_in_place(processor, layout, (polyglue_mutable_bytes_view){pixels, sizeof(pixels)}, NULL) == POLYGLUE_OK);
    CHECK(memcmp(pixels, expected, sizeof(expected)) == 0);

    uint8_t bgra[] = {0, 0, 255, 7, 255, 0, 0, 200};
    const uint8_t bgraExpected[] = {77, 77, 77, 7, 29, 29, 29, 200};
    const polyglue_camera_value_frame_layout bgraLayout = {2, 1, 8, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_BGRA_8};
    CHECK(polyglue_camera_call_image_processor_process_in_place(processor, bgraLayout, (polyglue_mutable_bytes_view){bgra, sizeof(bgra)}, NULL) == POLYGLUE_OK);
    CHECK(memcmp(bgra, bgraExpected, sizeof(bgraExpected)) == 0);
}

static void check_invalid(polyglue_token processor) {
    uint8_t pixels[12] = {0};
    const polyglue_mutable_bytes_view view = {pixels, sizeof(pixels)};
    const polyglue_camera_value_frame_layout narrow = {2, 2, 5, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_RGB_8};
    const polyglue_camera_value_frame_layout shortBuffer = {2, 2, 8, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_RGBA_8};
    const polyglue_camera_value_frame_layout empty = {0, 1, 3, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_RGB_8};
    const polyglue_camera_value_frame_layout unknown = {1, 1, 4, (polyglue_camera_enum_pixel_format)7};
    CHECK(polyglue_camera_call_image_processor_process_in_place(processor, narrow, view, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_camera_call_image_processor_process_in_place(processor, shortBuffer, view, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_camera_call_image_processor_process_in_place(processor, empty, view, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_camera_call_image_processor_process_in_place(processor, unknown, view, NULL) == POLYGLUE_INVALID_ARGUMENT);

    for (size_t index = 0; index < sizeof(pixels); ++index) {
        CHECK(pixels[index] == 0);
    }
}

int main(void) {
    polyglue_token context = {0};
    polyglue_token processor = {0};
    CHECK(polyglue_runtime_context(&context) == POLYGLUE_OK);
    CHECK(polyglue_camera_static_image_processor_create(&processor, NULL) == POLYGLUE_OK);

    check_known_pixels(processor);
    const Fixture fixtures[] = {
        fixture_of("RGB8 tight 4x3", 4, 3, 12, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_RGB_8),
        fixture_of("RGB8 odd 5x3 with padded stride", 5, 3, 17, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_RGB_8),
        fixture_of("RGBA8 2x2 with padded stride", 2, 2, 12, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_RGBA_8),
        fixture_of("BGRA8 odd 3x3 with padded stride", 3, 3, 13, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_BGRA_8),
        fixture_of("RGB8 1x1", 1, 1, 3, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_RGB_8),
        fixture_of("BGRA8 1x7", 1, 7, 5, POLYGLUE_CAMERA_ENUM_PIXEL_FORMAT_BGRA_8),
    };

    for (size_t index = 0; index < sizeof(fixtures) / sizeof(fixtures[0]); ++index) {
        check_fixture(processor, context, &fixtures[index]);
    }

    check_invalid(processor);
    CHECK(polyglue_provider_release(processor) == POLYGLUE_OK);
    puts("C camera fixture checks passed");
    return 0;
}
