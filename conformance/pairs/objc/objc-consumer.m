#import "objc-consumer.h"

#import <polyglue/objc-status.h>
#import "objc-cases.h"

NS_ASSUME_NONNULL_BEGIN

@interface ObjcConsumer ()

@property(nonatomic, readonly) id<PairsPartner> partner;
@property(nonatomic, readonly) ObjcRecorder *recorder;

@end

@implementation ObjcConsumer

- (instancetype)initWithPartner:(id<PairsPartner>)partner recorder:(ObjcRecorder *)recorder {
    self = [super init];

    if (self != nil) {
        _partner = partner;
        _recorder = recorder;
    }

    return self;
}

- (void)verify {
    [self.recorder run:ObjcCases.booleans
        next:^id(NSNumber *value) {
          BOOL result = 0;
          return [self.partner nextBool:value.boolValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          BOOL result = 0;
          return [self.partner echoBool:value.boolValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.int8
        next:^id(NSNumber *value) {
          int8_t result = 0;
          return [self.partner nextInt8:value.charValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          int8_t result = 0;
          return [self.partner echoInt8:value.charValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.int16
        next:^id(NSNumber *value) {
          int16_t result = 0;
          return [self.partner nextInt16:value.shortValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          int16_t result = 0;
          return [self.partner echoInt16:value.shortValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.int32
        next:^id(NSNumber *value) {
          int32_t result = 0;
          return [self.partner nextInt32:value.intValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          int32_t result = 0;
          return [self.partner echoInt32:value.intValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.int64
        next:^id(NSNumber *value) {
          int64_t result = 0;
          return [self.partner nextInt64:value.longLongValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          int64_t result = 0;
          return [self.partner echoInt64:value.longLongValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.uint8
        next:^id(NSNumber *value) {
          uint8_t result = 0;
          return [self.partner nextUint8:value.unsignedCharValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          uint8_t result = 0;
          return [self.partner echoUint8:value.unsignedCharValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.uint16
        next:^id(NSNumber *value) {
          uint16_t result = 0;
          return [self.partner nextUint16:value.unsignedShortValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          uint16_t result = 0;
          return [self.partner echoUint16:value.unsignedShortValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.uint32
        next:^id(NSNumber *value) {
          uint32_t result = 0;
          return [self.partner nextUint32:value.unsignedIntValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          uint32_t result = 0;
          return [self.partner echoUint32:value.unsignedIntValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.uint64
        next:^id(NSNumber *value) {
          uint64_t result = 0;
          return [self.partner nextUint64:value.unsignedLongLongValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          uint64_t result = 0;
          return [self.partner echoUint64:value.unsignedLongLongValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.float32
        next:^id(NSNumber *value) {
          float result = 0;
          return [self.partner nextFloat32:value.floatValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          float result = 0;
          return [self.partner echoFloat32:value.floatValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.float64
        next:^id(NSNumber *value) {
          double result = 0;
          return [self.partner nextFloat64:value.doubleValue result:&result error:NULL] ? @(result) : nil;
        }
        echo:^id(NSNumber *value) {
          double result = 0;
          return [self.partner echoFloat64:value.doubleValue result:&result error:NULL] ? @(result) : nil;
        }];
    [self.recorder run:ObjcCases.texts
        next:^id(NSString *value) {
          return [self.partner nextText:value error:NULL];
        }
        echo:^id(NSString *value) {
          return [self.partner echoText:value error:NULL];
        }];
    [self.recorder run:ObjcCases.bytes
        next:^id(NSData *value) {
          return [self.partner nextBytes:value error:NULL];
        }
        echo:^id(NSData *value) {
          return [self.partner echoBytes:value error:NULL];
        }];

    [self verifyMalformedText];
}

// Text without a UTF-8 form fails before it leaves the caller, and a provider that returns it fails its call.
- (void)verifyMalformedText {
    const NSInteger sent = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner echoText:ObjcCases.malformedText error:error] != nil;
    }];
    const NSInteger received = [ObjcRecorder failure:^BOOL(NSError **error) {
      return [self.partner malformedTextWithError:error] != nil;
    }];
    [self.recorder require:sent == PolyGlueStatusInvalidArgument && received != PolyGlueStatusOk id:@"strings.string.invalid-encoding" usage:@"invalid-values"];
}

@end

NS_ASSUME_NONNULL_END
