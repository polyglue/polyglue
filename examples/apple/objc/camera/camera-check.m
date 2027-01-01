@import CameraObjc;

#import <polyglue/objc/data.h>
#import <polyglue/objc/error.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #__VA_ARGS__); abort(); } } while (0)

static uint64_t copies(void) {
    uint64_t count = 0;
    uint64_t bytes = 0;
    [PolyGlueData getCopies:&count bytes:&bytes];
    return count;
}

static NSData *fixture(CamFrameLayout *layout) {
    const NSUInteger channels = layout.format == CamPixelFormatRgb8 ? 3 : 4;
    const NSUInteger size = (NSUInteger)layout.stride * (NSUInteger)(layout.height - 1) + (NSUInteger)layout.width * channels;
    NSMutableData *pixels = [NSMutableData dataWithLength:size];
    uint8_t *bytes = pixels.mutableBytes;

    for (NSUInteger index = 0; index < size; ++index) {
        bytes[index] = (uint8_t)(index * 37 + 11);
    }

    return pixels;
}

/* An independent reference of the conversion: (77 * red + 150 * green + 29 * blue + 128) >> 8, with alpha and row padding unchanged. */
static NSData *reference(CamFrameLayout *layout, NSData *source) {
    NSMutableData *output = [source mutableCopy];
    uint8_t *bytes = output.mutableBytes;
    const NSUInteger channels = layout.format == CamPixelFormatRgb8 ? 3 : 4;
    const BOOL bgra = layout.format == CamPixelFormatBgra8;

    for (int32_t row = 0; row < layout.height; ++row) {
        for (int32_t column = 0; column < layout.width; ++column) {
            uint8_t *pixel = bytes + (NSUInteger)row * (NSUInteger)layout.stride + (NSUInteger)column * channels;
            const unsigned red = pixel[bgra ? 2 : 0];
            const unsigned green = pixel[1];
            const unsigned blue = pixel[bgra ? 0 : 2];
            const uint8_t gray = (uint8_t)((77 * red + 150 * green + 29 * blue + 128) >> 8);
            pixel[0] = gray;
            pixel[1] = gray;
            pixel[2] = gray;
        }
    }

    return output;
}

/* NSMutableData is written in place without a copy, NSData is read as a borrowed view, and a DataRef inside a frame record is shared. */
static void checkFixture(CamImageProcessor *processor, CamFrameLayout *layout) {
    NSError *error = nil;
    NSData *source = fixture(layout);
    NSData *expected = reference(layout, source);

    NSMutableData *inPlace = [source mutableCopy];
    uint64_t before = copies();
    CHECK([processor processInPlace:layout data:inPlace error:&error] && error == nil);
    CHECK([inPlace isEqualToData:expected] && copies() == before);

    before = copies();
    PolyGlueData *viewed = [processor process:layout data:source error:&error];
    CHECK(viewed != nil && copies() == before + 1 && [[viewed bytesWithError:&error] isEqualToData:expected]);

    PolyGlueData *owner = [PolyGlueData dataWithBytesOfData:source error:&error];
    CamCameraFrame *frame = [[CamCameraFrame alloc] initWithLayout:layout capturedAt:[NSDate dateWithTimeIntervalSince1970:1700000000] data:owner];
    before = copies();
    CamCameraFrame *converted = [processor grayscale:frame error:&error];
    CHECK(converted != nil && copies() == before + 1 && [[converted.data bytesWithError:&error] isEqualToData:expected]);
    CHECK([[owner bytesWithError:&error] isEqualToData:source] && converted.capturedAt.timeIntervalSince1970 == 1700000000);
}

/* A frame that does not fit its layout is rejected before C++ writes a single byte. */
static void checkInvalid(CamImageProcessor *processor) {
    NSArray<CamFrameLayout *> *layouts = @[
        [[CamFrameLayout alloc] initWithWidth:2 height:2 stride:5 format:CamPixelFormatRgb8],
        [[CamFrameLayout alloc] initWithWidth:2 height:2 stride:8 format:CamPixelFormatRgba8],
        [[CamFrameLayout alloc] initWithWidth:0 height:1 stride:3 format:CamPixelFormatRgb8],
    ];

    for (CamFrameLayout *layout in layouts) {
        NSError *error = nil;
        NSMutableData *pixels = [NSMutableData dataWithLength:12];
        CHECK(![processor processInPlace:layout data:pixels error:&error]);
        CHECK(error.code == PolyGlueStatusInvalidArgument && [pixels isEqualToData:[NSMutableData dataWithLength:12]]);
    }
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        CamImageProcessor *processor = [CamImageProcessor createWithError:&error];
        CHECK(processor != nil && error == nil);

        checkFixture(processor, [[CamFrameLayout alloc] initWithWidth:4 height:3 stride:12 format:CamPixelFormatRgb8]);
        checkFixture(processor, [[CamFrameLayout alloc] initWithWidth:5 height:3 stride:17 format:CamPixelFormatRgb8]);
        checkFixture(processor, [[CamFrameLayout alloc] initWithWidth:2 height:2 stride:12 format:CamPixelFormatRgba8]);
        checkFixture(processor, [[CamFrameLayout alloc] initWithWidth:3 height:3 stride:13 format:CamPixelFormatBgra8]);
        checkInvalid(processor);
        printf("Objective-C camera passed\n");
    }

    return 0;
}
