#import <polyglue/objc/error.h>
#import <polyglue/objc/service-registry.h>
#import "options-availability.h"
#import "options-batch.h"
#import "options-numeric-lists.h"
#import "options-options-store.h"
#import "options-options.h"
#import "options-settings.h"
#import "objc-options-store.h"
#import "options-fixture.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); abort(); } } while (0)

// The default lists with other samples.
static OptionsNumericLists *numericLists(NSArray<NSNumber *> *samples) {
    OptionsNumericLists *lists = [[OptionsNumericLists alloc] init];
    return [[OptionsNumericLists alloc] initWithSwitches:lists.switches int8Values:lists.int8Values uint8Values:lists.uint8Values int16Values:lists.int16Values uint16Values:lists.uint16Values int32Values:lists.int32Values uint32Values:lists.uint32Values int64Values:lists.int64Values uint64Values:lists.uint64Values samples:samples measurements:lists.measurements];
}

int main(void) {
    @autoreleasepool {
        CHECK(polyglue_fixture_set_options() == POLYGLUE_OK);
        NSError *error = nil;
        id<OptionsOptionsStore> client = [PolyGlueServiceRegistry get:@protocol(OptionsOptionsStore) error:&error];
        CHECK(client != nil);

        OptionsOptions *selected = nil;
        NSNumber *number = nil;
        NSString *text = nil;
        CHECK([client select:nil result:&selected error:&error] && selected == nil && error == nil);
        CHECK([client missingWithResult:&selected error:&error] && selected == nil && error == nil);
        CHECK([client text:@"" result:&text error:&error] && [text isEqualToString:@""] && error == nil);
        CHECK([client text:nil result:&text error:&error] && text == nil && error == nil);
        CHECK(![client text:@"fail" result:&text error:&error] && error.code == PolyGlueStatusProviderFailed);

        CHECK([client wide:@(UINT64_MAX) result:&number error:&error] && number.unsignedLongLongValue == UINT64_MAX && error == nil);
        CHECK(![client wide:@(-1) result:&number error:&error] && error.code == PolyGlueStatusInvalidArgument);
        CHECK(![client wide:@(YES) result:&number error:&error] && error.code == PolyGlueStatusInvalidArgument);
        CHECK(![client wide:@1.25 result:&number error:&error] && error.code == PolyGlueStatusInvalidArgument);
        CHECK([client ratio:@(-0.0f) result:&number error:&error] && signbit(number.floatValue));
        CHECK(![client ratio:@(DBL_MAX) result:&number error:&error] && error.code == PolyGlueStatusInvalidArgument);
        CHECK(![client ratio:@1 result:&number error:&error] && error.code == PolyGlueStatusInvalidArgument);

        NSMutableData *bytes = [NSMutableData dataWithLength:2];
        ((uint8_t *)bytes.mutableBytes)[1] = 255;
        NSData * const original = [bytes copy];
        OptionsOptions *options = [[OptionsOptions alloc] initWithLabel:@"" payload:bytes enabled:@(NO) limit:@0 ratio:@(-0.0f) availability:@(OptionsAvailabilityUnknown)];
        ((uint8_t *)bytes.mutableBytes)[1] = 0;
        CHECK([client select:options result:&selected error:&error] && [selected isEqual:options] && selected.hash == options.hash);
        CHECK([selected.payload isEqualToData:original] && selected.enabled != nil && !selected.enabled.boolValue);
        OptionsOptions *absentFields = [[OptionsOptions alloc] initWithLabel:nil payload:nil enabled:nil limit:nil ratio:nil availability:nil];
        CHECK([client select:absentFields result:&selected error:&error] && [selected isEqual:absentFields] && selected.payload == nil);

        OptionsOptions *defaults = [[OptionsOptions alloc] init];
        CHECK([client select:defaults result:&selected error:&error] && [selected isEqual:defaults]);
        const char greeting[] = "New user\x00\xf0\x9f\x92\xa1";
        NSData *greetingBytes = [selected.label dataUsingEncoding:NSUTF8StringEncoding];
        CHECK([greetingBytes isEqualToData:[NSData dataWithBytes:greeting length:sizeof(greeting) - 1]]);
        CHECK(selected.enabled != nil && !selected.enabled.boolValue && signbit(selected.ratio.floatValue) && selected.availability.intValue == INT32_MIN);
        OptionsOptions *cleared = [[OptionsOptions alloc] initWithLabel:nil payload:nil enabled:@NO limit:@0 ratio:nil availability:nil];
        CHECK([client select:cleared result:&selected error:&error] && selected.label == nil && [selected.limit isEqual:@0]);

        OptionsSettings *settings = [[OptionsSettings alloc] initWithAccountId:7];
        CHECK(settings.accountId == 7 && settings.maximum == UINT64_MAX && settings.availability == OptionsAvailabilityActive && settings.payload == nil);
        CHECK(settings.switches.count == 2 && settings.switches[0].boolValue && !settings.switches[1].boolValue);
        CHECK(settings.maxima.count == 1 && settings.maxima[0].unsignedLongLongValue == UINT64_MAX && settings.samples == nil);
        CHECK([[client settings:settings error:&error] isEqual:settings]);
        NSArray<NSNumber *> *array = @[@(UINT64_MAX), @(UINT64_C(9007199254740993))];
        NSArray<NSNumber *> *received = [client exact:array error:&error];
        CHECK(error == nil && [received isEqualToArray:array] && received[0].unsignedLongLongValue == UINT64_MAX && received[1].unsignedLongLongValue == UINT64_C(9007199254740993));
        CHECK([client exact:@[@(-1)] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
        CHECK([client exact:settings.switches error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);

        NSMutableArray<NSNumber *> *samples = [NSMutableArray arrayWithArray:@[@(-0.0f), @(INFINITY), @(NAN)]];
        settings = [[OptionsSettings alloc] initWithMaximum:1 accountId:8 availability:OptionsAvailabilityActive payload:nil switches:@[] maxima:@[] samples:samples];
        [samples removeAllObjects];
        OptionsSettings *roundTrip = [client settings:settings error:&error];
        CHECK([roundTrip isEqual:settings] && roundTrip.hash == settings.hash && signbit(roundTrip.samples[0].floatValue));
        CHECK(isinf(roundTrip.samples[1].floatValue) && isnan(roundTrip.samples[2].floatValue));
        NSArray<NSNumber *> *optionalSamples = nil;
        CHECK([client samples:@[] result:&optionalSamples error:&error] && optionalSamples != nil && optionalSamples.count == 0);
        CHECK([client samples:nil result:&optionalSamples error:&error] && optionalSamples == nil);
        settings = [[OptionsSettings alloc] initWithMaximum:1 accountId:8 availability:OptionsAvailabilityActive payload:nil switches:@[] maxima:@[] samples:@[]];
        roundTrip = [client settings:settings error:&error];
        CHECK(roundTrip.samples != nil && roundTrip.samples.count == 0 && [roundTrip isEqual:settings]);

        OptionsOptions *invalidBoolean = [[OptionsOptions alloc] initWithLabel:nil payload:nil enabled:@0 limit:nil ratio:nil availability:nil];
        CHECK(![client select:invalidBoolean result:&selected error:&error] && error.code == PolyGlueStatusInvalidArgument);
        OptionsOptions *invalidAvailability = [[OptionsOptions alloc] initWithLabel:nil payload:nil enabled:nil limit:nil ratio:nil availability:@0];
        CHECK(![client select:invalidAvailability result:&selected error:&error] && error.code == PolyGlueStatusInvalidArgument);

        const unsigned char sequence[] = {0xef, 0xbb, 0xbf, 'e', 0xcc, 0x81, 0, 0xf0, 0x9f, 0x92, 0xa1};
        NSString *name = [[NSString alloc] initWithBytes:sequence + 3 length:sizeof(sequence) - 3 encoding:NSUTF8StringEncoding];
        name = [@"\uFEFF" stringByAppendingString:name];
        NSArray<NSString *> *names = @[name, @"", name];
        NSArray<NSString *> *returnedNames = [client texts:names error:&error];
        CHECK([returnedNames isEqualToArray:names] && returnedNames.count == 3 && error == nil);
        CHECK([[returnedNames.firstObject dataUsingEncoding:NSUTF8StringEncoding] isEqualToData:[NSData dataWithBytes:sequence length:sizeof(sequence)]]);
        CHECK([client texts:@[] error:&error].count == 0 && error == nil);
        CHECK([client texts:(NSArray<NSString *> *)(id)@[@42] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
        NSString *largeText = [@"" stringByPaddingToLength:64 * 1024 * 1024 + 1 withString:@"x" startingAtIndex:0];
        CHECK(([client texts:@[largeText] error:&error] == nil && error.code == PolyGlueStatusResourceExhausted));

        NSMutableData *mutableBlob = [original mutableCopy];
        NSMutableArray<NSData *> *inputBlobs = [NSMutableArray arrayWithArray:@[mutableBlob, [NSData data], mutableBlob]];
        NSMutableString *mutableName = [name mutableCopy];
        NSArray<NSString *> *inputNames = @[mutableName, @"", mutableName];
        OptionsBatch *batch = [[OptionsBatch alloc] initWithNames:inputNames blobs:inputBlobs];
        [inputBlobs removeAllObjects];
        OptionsBatch *out = [client batch:batch error:&error];
        CHECK([out isEqual:batch] && out.hash == batch.hash && [out.names isEqualToArray:names]);
        CHECK(out.blobs.count == 3 && [out.blobs[0] isEqualToData:original] && out.blobs[1].length == 0 && [out.blobs[2] isEqualToData:original]);
        CHECK(![out.blobs[0] isKindOfClass:[NSMutableData class]]);
        CHECK([client batch:[[OptionsBatch alloc] init] error:&error].blobs == nil);
        OptionsBatch *emptyBlobs = [[OptionsBatch alloc] initWithNames:@[] blobs:@[]];
        CHECK([client batch:emptyBlobs error:&error].blobs != nil && [client batch:emptyBlobs error:&error].blobs.count == 0);
        NSString *defaultName = [[NSString alloc] initWithBytes:greeting length:sizeof(greeting) - 1 encoding:NSUTF8StringEncoding];
        CHECK(([[[OptionsBatch alloc] init].names isEqualToArray:@[defaultName, @"", defaultName]]));

        NSArray<NSNumber *> *wideBoxes = @[@(UINT64_MAX), @(UINT64_C(9007199254740993)), @(UINT64_MAX)];
        NSArray<NSNumber *> *boxed = [client boxes:wideBoxes error:&error];
        CHECK([boxed isEqualToArray:wideBoxes] && boxed[0].unsignedLongLongValue == UINT64_MAX && boxed[1].unsignedLongLongValue == UINT64_C(9007199254740993));
        CHECK([client boxes:@[] error:&error].count == 0 && error == nil);
        CHECK([client boxes:@[@(-1)] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
        CHECK([client boxes:@[@YES] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
        CHECK([client boxes:@[@1.0] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);
        NSArray<NSNumber *> *bools = @[@YES, @NO, @YES];
        CHECK([[client bits:bools error:&error] isEqualToArray:bools] && error == nil);
        CHECK([client bits:@[@1] error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);

        NSMutableArray<NSNumber *> *floatList = [NSMutableArray arrayWithArray:@[@(-0.0f), @(INFINITY), @(NAN)]];
        OptionsNumericLists *numeric = numericLists(floatList);
        [floatList removeAllObjects];
        OptionsNumericLists *numericResult = [client numbers:numeric error:&error];
        CHECK([numericResult isEqual:numeric] && numericResult.hash == numeric.hash);
        CHECK(signbit(numericResult.samples[0].floatValue) && isinf(numericResult.samples[1].floatValue) && isnan(numericResult.samples[2].floatValue));
        CHECK(signbit(numericResult.measurements[0].doubleValue) && numericResult.measurements[1].doubleValue == 1.5);
        CHECK(numericResult.int8Values[0].charValue == INT8_MIN && numericResult.int8Values[1].charValue == INT8_MAX && numericResult.uint8Values[1].unsignedCharValue == UINT8_MAX);
        CHECK(numericResult.int16Values[0].shortValue == INT16_MIN && numericResult.int16Values[1].shortValue == INT16_MAX && numericResult.uint16Values[1].unsignedShortValue == UINT16_MAX);
        CHECK(numericResult.int32Values[0].intValue == INT32_MIN && numericResult.int32Values[1].intValue == INT32_MAX && numericResult.uint32Values[1].unsignedIntValue == UINT32_MAX);
        CHECK(numericResult.int64Values[0].longLongValue == INT64_MIN && numericResult.int64Values[1].longLongValue == INT64_MAX && numericResult.uint64Values[0].unsignedLongLongValue == UINT64_MAX);
        OptionsNumericLists *positiveZero = numericLists(@[@(0.0f), @(INFINITY), @(NAN)]);
        CHECK(![numericResult isEqual:positiveZero]);
        CHECK([client numbers:[[OptionsNumericLists alloc] init] error:&error].samples == nil);
        OptionsNumericLists *emptySamples = numericLists(@[]);
        CHECK([client numbers:emptySamples error:&error].samples != nil && [client numbers:emptySamples error:&error].samples.count == 0);

        // A number that its type cannot hold is refused where it crosses.
        CHECK([client numbers:numericLists(@[@(DBL_MAX)]) error:&error] == nil && error.code == PolyGlueStatusInvalidArgument);

        CHECK([PolyGlueServiceRegistry set:@protocol(OptionsOptionsStore) object:[ObjcOptionsStore new] error:&error]);
        CHECK(polyglue_fixture_verify_options() == POLYGLUE_OK);
        CHECK([PolyGlueServiceRegistry clear:@protocol(OptionsOptionsStore) error:&error]);
    }
}
