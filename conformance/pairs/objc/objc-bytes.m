#import "objc-bytes.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcBytes

+ (NSData *)from:(int32_t)first size:(int32_t)size {
    NSMutableData *data = [NSMutableData dataWithLength:(NSUInteger)size];
    uint8_t *items = data.mutableBytes;

    for (int32_t index = 0; index < size; ++index) {
        items[index] = (uint8_t)(first + index);
    }

    return data;
}

+ (nullable PolyGlueObjcData *)create:(int32_t)first size:(int32_t)size error:(NSError *_Nullable *_Nullable)error {
    PolyGlueObjcData *data = [PolyGlueObjcData dataWithLength:(NSUInteger)size error:error];
    return data != nil && [self write:[self from:first size:size] to:data error:error] ? data : nil;
}

+ (BOOL)write:(NSData *)bytes to:(PolyGlueObjcData *)data error:(NSError *_Nullable *_Nullable)error {
    return [data
        writeBytes:^(uint8_t *target, NSUInteger length) {
          [bytes getBytes:target length:length];
        }
             error:error];
}

+ (BOOL)are:(nullable PolyGlueObjcData *)data from:(int32_t)first size:(int32_t)size {
    return [[data bytesWithError:NULL] isEqualToData:[self from:first size:size]];
}

+ (uint32_t)sum:(NSData *)bytes {
    const uint8_t *items = bytes.bytes;
    uint32_t sum = 0;

    for (NSUInteger index = 0; index < bytes.length; ++index) {
        sum += items[index];
    }

    return sum;
}

@end

NS_ASSUME_NONNULL_END
