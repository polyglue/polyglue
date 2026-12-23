#import "objc-partner.h"

#import "objc-cases.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcPartner

- (BOOL)nextBool:(BOOL)value result:(BOOL *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.booleans follow:@(value) error:error];
    *result = next.boolValue;
    return next != nil;
}

- (BOOL)nextInt8:(int8_t)value result:(int8_t *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.int8 follow:@(value) error:error];
    *result = next.charValue;
    return next != nil;
}

- (BOOL)nextInt16:(int16_t)value result:(int16_t *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.int16 follow:@(value) error:error];
    *result = next.shortValue;
    return next != nil;
}

- (BOOL)nextInt32:(int32_t)value result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.int32 follow:@(value) error:error];
    *result = next.intValue;
    return next != nil;
}

- (BOOL)nextInt64:(int64_t)value result:(int64_t *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.int64 follow:@(value) error:error];
    *result = next.longLongValue;
    return next != nil;
}

- (BOOL)nextUint8:(uint8_t)value result:(uint8_t *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.uint8 follow:@(value) error:error];
    *result = next.unsignedCharValue;
    return next != nil;
}

- (BOOL)nextUint16:(uint16_t)value result:(uint16_t *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.uint16 follow:@(value) error:error];
    *result = next.unsignedShortValue;
    return next != nil;
}

- (BOOL)nextUint32:(uint32_t)value result:(uint32_t *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.uint32 follow:@(value) error:error];
    *result = next.unsignedIntValue;
    return next != nil;
}

- (BOOL)nextUint64:(uint64_t)value result:(uint64_t *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.uint64 follow:@(value) error:error];
    *result = next.unsignedLongLongValue;
    return next != nil;
}

- (BOOL)nextFloat32:(float)value result:(float *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.float32 follow:@(value) error:error];
    *result = next.floatValue;
    return next != nil;
}

- (BOOL)nextFloat64:(double)value result:(double *)result error:(NSError *_Nullable *_Nullable)error {
    NSNumber *next = [ObjcCases.float64 follow:@(value) error:error];
    *result = next.doubleValue;
    return next != nil;
}

- (nullable NSString *)nextText:(NSString *)value error:(NSError *_Nullable *_Nullable)error {
    return [ObjcCases.texts follow:value error:error];
}

- (nullable NSData *)nextBytes:(NSData *)value error:(NSError *_Nullable *_Nullable)error {
    return [ObjcCases.bytes follow:value error:error];
}

- (BOOL)echoBool:(BOOL)value result:(BOOL *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoInt8:(int8_t)value result:(int8_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoInt16:(int16_t)value result:(int16_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoInt32:(int32_t)value result:(int32_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoInt64:(int64_t)value result:(int64_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoUint8:(uint8_t)value result:(uint8_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoUint16:(uint16_t)value result:(uint16_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoUint32:(uint32_t)value result:(uint32_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoUint64:(uint64_t)value result:(uint64_t *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoFloat32:(float)value result:(float *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (BOOL)echoFloat64:(double)value result:(double *)result error:(NSError *_Nullable *_Nullable)error {
    *result = value;
    return YES;
}

- (nullable NSString *)echoText:(NSString *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSData *)echoBytes:(NSData *)value error:(NSError *_Nullable *_Nullable)error {
    return value;
}

- (nullable NSString *)malformedTextWithError:(NSError *_Nullable *_Nullable)error {
    return ObjcCases.malformedText;
}

@end

NS_ASSUME_NONNULL_END
