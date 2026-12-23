#import "objc-cases.h"

#include <float.h>
#include <math.h>

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcCases

+ (ObjcTable<NSNumber *> *)booleans {
    return [[ObjcTable alloc] initWithIds:@[ @"scalars.bool.false", @"scalars.bool.true" ] values:@[ @NO, @YES ]];
}

+ (ObjcTable<NSNumber *> *)int8 {
    return [self numbers:@"int8" values:@[ @((int8_t)INT8_MIN), @((int8_t)INT8_MAX), @((int8_t)0) ]];
}

+ (ObjcTable<NSNumber *> *)int16 {
    return [self numbers:@"int16" values:@[ @((int16_t)INT16_MIN), @((int16_t)INT16_MAX), @((int16_t)0) ]];
}

+ (ObjcTable<NSNumber *> *)int32 {
    return [self numbers:@"int32" values:@[ @((int32_t)INT32_MIN), @((int32_t)INT32_MAX), @((int32_t)0) ]];
}

+ (ObjcTable<NSNumber *> *)int64 {
    return [self numbers:@"int64" values:@[ @((int64_t)INT64_MIN), @((int64_t)INT64_MAX), @((int64_t)0) ]];
}

+ (ObjcTable<NSNumber *> *)uint8 {
    return [self numbers:@"uint8" values:@[ @((uint8_t)0), @((uint8_t)UINT8_MAX), @((uint8_t)0) ]];
}

+ (ObjcTable<NSNumber *> *)uint16 {
    return [self numbers:@"uint16" values:@[ @((uint16_t)0), @((uint16_t)UINT16_MAX), @((uint16_t)0) ]];
}

+ (ObjcTable<NSNumber *> *)uint32 {
    return [self numbers:@"uint32" values:@[ @((uint32_t)0), @((uint32_t)UINT32_MAX), @((uint32_t)0) ]];
}

+ (ObjcTable<NSNumber *> *)uint64 {
    return [self numbers:@"uint64" values:@[ @((uint64_t)0), @((uint64_t)UINT64_MAX), @((uint64_t)0) ]];
}

+ (ObjcTable<NSNumber *> *)float32 {
    return [self fractions:@"float32" values:@[ @(-0.0f), @((float)NAN), @((float)INFINITY), @(FLT_TRUE_MIN), @(FLT_MAX) ]];
}

+ (ObjcTable<NSNumber *> *)float64 {
    return [self fractions:@"float64" values:@[ @(-0.0), @((double)NAN), @((double)INFINITY), @(DBL_TRUE_MIN), @(DBL_MAX) ]];
}

// The accents of the word are separate code points, so a host that normalizes text fails.
+ (ObjcTable<NSString *> *)texts {
    NSString *word = @"Ac\u0327a\u0303o \u6771\u4EAC \U0001F389";
    NSString *split = [[NSString alloc] initWithBytes:"a\0b" length:3 encoding:NSUTF8StringEncoding];
    return [[ObjcTable alloc] initWithIds:@[ @"strings.string.empty", @"strings.string.unicode", @"strings.string.embedded-nul" ] values:@[ @"", word, split ]];
}

+ (ObjcTable<NSData *> *)bytes {
    const uint8_t few[] = {0, 1, 0, 255};
    NSMutableData *large = [NSMutableData dataWithLength:1 << 20];
    uint8_t *items = large.mutableBytes;

    for (NSUInteger index = 0; index < large.length; ++index) {
        items[index] = (uint8_t)(index * 31 % 251);
    }

    return [[ObjcTable alloc] initWithIds:@[ @"strings.bytes.empty", @"strings.bytes.embedded-nul", @"strings.bytes.large" ] values:@[ NSData.data, [NSData dataWithBytes:few length:sizeof(few)], large ]];
}

+ (NSString *)malformedText {
    const unichar units[] = {0x61, 0xD800, 0x62};
    return [NSString stringWithCharacters:units length:3];
}

+ (ObjcTable<NSNumber *> *)numbers:(NSString *)type values:(NSArray<NSNumber *> *)values {
    return [self table:type names:@[ @"minimum", @"maximum", @"zero" ] values:values];
}

+ (ObjcTable<NSNumber *> *)fractions:(NSString *)type values:(NSArray<NSNumber *> *)values {
    return [self table:type names:@[ @"negative-zero", @"nan", @"infinity", @"subnormal", @"maximum" ] values:values];
}

+ (ObjcTable<NSNumber *> *)table:(NSString *)type names:(NSArray<NSString *> *)names values:(NSArray<NSNumber *> *)values {
    NSMutableArray<NSString *> *ids = [NSMutableArray array];

    for (NSString *name in names) {
        [ids addObject:[NSString stringWithFormat:@"scalars.%@.%@", type, name]];
    }

    return [[ObjcTable alloc] initWithIds:ids values:values];
}

@end

NS_ASSUME_NONNULL_END
