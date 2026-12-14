#import "objc-timeline-retoucher.h"

@implementation ObjcTimelineRetoucher {
    PolyGlueObjcData *storedPinned;
}

- (nullable PolyGlueObjcData *)pinned {
    return storedPinned;
}

- (BOOL)measure:(NSData *)photo result:(uint32_t *)result error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    const uint8_t *bytes = photo.bytes;
    uint32_t sum = 0;

    for (NSUInteger index = 0; index < photo.length; index++) {
        sum += bytes[index];
    }

    *result = sum;
    return YES;
}

- (BOOL)brighten:(NSMutableData *)photo error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    uint8_t *bytes = photo.mutableBytes;

    for (NSUInteger index = 0; index < photo.length; index++) {
        bytes[index] += 10;
    }

    return YES;
}

- (BOOL)pin:(PolyGlueObjcData *)photo error:(NSError *_Nullable *_Nullable)error {
    (void)error;
    storedPinned = photo;
    return YES;
}

- (nullable PolyGlueObjcData *)print:(int32_t)size error:(NSError *_Nullable *_Nullable)error {
    NSMutableData *bytes = [NSMutableData dataWithLength:(NSUInteger)size];
    uint8_t *printed = bytes.mutableBytes;

    for (int32_t index = 0; index < size; index++) {
        printed[index] = (uint8_t)(7 + index);
    }

    return [PolyGlueObjcData dataWithBytesOfData:bytes error:error];
}

@end
