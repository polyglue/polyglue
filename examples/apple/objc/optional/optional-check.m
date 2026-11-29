#import "objc-options-store.h"
#import "options-fixture.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); abort(); } } while (0)

int main(void) {
    @autoreleasepool {
        pg_token context = {0};
        pg_token native = {0};
        CHECK(pg_context_open(&context) == PG_OK);
        CHECK(pg_fixture_bind_options(context, &native) == PG_OK);
        NSError *error = nil;
        PGObjcProvider *owner = [PGObjcProvider retainingNativeOwner:native error:&error];
        CHECK(owner != nil);
        CHECK(pg_provider_release(native) == PG_OK);
        id<PGOptionsOptionsStore> client = PGOptionsOptionsStoreConnect(owner, &error);
        CHECK(client != nil);

        PGOptionsOptions *selected = nil;
        NSNumber *number = nil;
        NSString *text = nil;
        CHECK([client select:nil result:&selected error:&error] && selected == nil && error == nil);
        CHECK([client missingWithResult:&selected error:&error] && selected == nil && error == nil);
        CHECK([client text:@"" result:&text error:&error] && [text isEqualToString:@""] && error == nil);
        CHECK([client text:nil result:&text error:&error] && text == nil && error == nil);
        CHECK(![client text:@"fail" result:&text error:&error] && error.code == PG_PROVIDER_FAILED);

        CHECK([client wide:@(UINT64_MAX) result:&number error:&error] && number.unsignedLongLongValue == UINT64_MAX && error == nil);
        CHECK(![client wide:@(-1) result:&number error:&error] && error.code == PG_INVALID_ARGUMENT);
        CHECK(![client wide:@(YES) result:&number error:&error] && error.code == PG_INVALID_ARGUMENT);
        CHECK(![client wide:@1.25 result:&number error:&error] && error.code == PG_INVALID_ARGUMENT);
        CHECK([client ratio:@(-0.0f) result:&number error:&error] && signbit(number.floatValue));
        CHECK(![client ratio:@(DBL_MAX) result:&number error:&error] && error.code == PG_INVALID_ARGUMENT);
        CHECK(![client ratio:@1 result:&number error:&error] && error.code == PG_INVALID_ARGUMENT);

        NSMutableData *bytes = [NSMutableData dataWithLength:2];
        ((uint8_t *)bytes.mutableBytes)[1] = 255;
        NSData * const original = [bytes copy];
        PGOptionsOptions *options = [[PGOptionsOptions alloc] initWithLabel:@"" payload:bytes enabled:@(NO) limit:@0 ratio:@(-0.0f) mode:@(PGOptionsModeUnknown)];
        ((uint8_t *)bytes.mutableBytes)[1] = 0;
        CHECK([client select:options result:&selected error:&error] && [selected isEqual:options] && selected.hash == options.hash);
        CHECK([selected.payload isEqualToData:original] && selected.enabled != nil && !selected.enabled.boolValue);
        PGOptionsOptions *absentFields = [[PGOptionsOptions alloc] initWithLabel:nil payload:nil enabled:nil limit:nil ratio:nil mode:nil];
        CHECK([client select:absentFields result:&selected error:&error] && [selected isEqual:absentFields] && selected.payload == nil);

        PGOptionsOptions *defaults = [PGOptionsOptions makeWithConfiguration:nil];
        CHECK([client select:defaults result:&selected error:&error] && [selected isEqual:defaults]);
        const char greeting[] = "New user\x00\xf0\x9f\x92\xa1";
        NSData *greetingBytes = [selected.label dataUsingEncoding:NSUTF8StringEncoding];
        CHECK([greetingBytes isEqualToData:[NSData dataWithBytes:greeting length:sizeof(greeting) - 1]]);
        CHECK(selected.enabled != nil && !selected.enabled.boolValue && signbit(selected.ratio.floatValue) && selected.mode.intValue == INT32_MIN);
        PGOptionsOptions *cleared = [PGOptionsOptions makeWithConfiguration:^(PGOptionsOptionsOptions *fields) {
            fields.label = nil;
            fields.limit = @0;
        }];
        CHECK([client select:cleared result:&selected error:&error] && selected.label == nil && [selected.limit isEqual:@0]);

        PGOptionsSettings *settings = [PGOptionsSettings makeWithAccountId:7 configure:nil];
        CHECK(settings.accountId == 7 && settings.maximum == UINT64_MAX && settings.mode == PGOptionsModeActive && settings.payload == nil);
        CHECK(settings.switches.count == 2 && [settings.switches valueAtIndex:0] && ![settings.switches valueAtIndex:1]);
        CHECK(settings.maxima.count == 1 && [settings.maxima valueAtIndex:0] == UINT64_MAX && settings.samples == nil);
        CHECK([[client settings:settings error:&error] isEqual:settings]);
        uint64_t source[] = {UINT64_MAX, UINT64_C(9007199254740993)};
        PGOptionsUInt64Array *array = [[PGOptionsUInt64Array alloc] initWithValues:source count:2 error:&error];
        source[0] = 0;
        PGOptionsUInt64Array *received = [client exact:array error:&error];
        CHECK(error == nil && received.count == 2 && [received valueAtIndex:0] == UINT64_MAX);
        CHECK([received valueAtIndex:1] == UINT64_C(9007199254740993) && [received isEqual:array] && received.hash == array.hash);
        CHECK([[PGOptionsUInt64Array alloc] initWithValues:NULL count:1 error:&error] == nil && error.code == PG_INVALID_ARGUMENT);
        const uint8_t invalidBytes[] = {2};
        CHECK([[PGOptionsBoolArray alloc] initWithValues:invalidBytes count:1 error:&error] == nil && error.code == PG_INVALID_ARGUMENT);
        CHECK([client exact:(PGOptionsUInt64Array *)(id)settings.switches error:&error] == nil && error.code == PG_INVALID_ARGUMENT);

        const float samples[] = {-0.0f, INFINITY, NAN};
        PGOptionsFloat32Array *sampleArray = [[PGOptionsFloat32Array alloc] initWithValues:samples count:3 error:&error];
        settings = [PGOptionsSettings makeWithAccountId:8 configure:^(PGOptionsSettingsOptions *fields) {
            fields.samples = sampleArray;
        }];
        PGOptionsSettings *roundTrip = [client settings:settings error:&error];
        CHECK([roundTrip isEqual:settings] && roundTrip.hash == settings.hash && signbit([roundTrip.samples valueAtIndex:0]));
        CHECK(isinf([roundTrip.samples valueAtIndex:1]) && isnan([roundTrip.samples valueAtIndex:2]));
        PGOptionsFloat32Array *empty = [[PGOptionsFloat32Array alloc] initWithValues:NULL count:0 error:&error];
        PGOptionsFloat32Array *optionalSamples = nil;
        CHECK([client samples:empty result:&optionalSamples error:&error] && optionalSamples != nil && optionalSamples.count == 0);
        CHECK([client samples:nil result:&optionalSamples error:&error] && optionalSamples == nil);
        settings = [PGOptionsSettings makeWithAccountId:8 configure:^(PGOptionsSettingsOptions *fields) {
            fields.samples = empty;
        }];
        roundTrip = [client settings:settings error:&error];
        CHECK(roundTrip.samples != nil && roundTrip.samples.count == 0 && [roundTrip isEqual:settings]);

        settings = [PGOptionsSettings makeWithAccountId:8 configure:^(PGOptionsSettingsOptions *fields) {
            fields.maximum = 0;
        }];
        CHECK(settings.accountId == 8 && settings.maximum == 0);

        PGOptionsOptions *invalidBoolean = [[PGOptionsOptions alloc] initWithLabel:nil payload:nil enabled:@0 limit:nil ratio:nil mode:nil];
        CHECK(![client select:invalidBoolean result:&selected error:&error] && error.code == PG_INVALID_ARGUMENT);
        PGOptionsOptions *invalidMode = [[PGOptionsOptions alloc] initWithLabel:nil payload:nil enabled:nil limit:nil ratio:nil mode:@0];
        CHECK(![client select:invalidMode result:&selected error:&error] && error.code == PG_INVALID_ARGUMENT);

        const unsigned char sequence[] = {0xef, 0xbb, 0xbf, 'e', 0xcc, 0x81, 0, 0xf0, 0x9f, 0x92, 0xa1};
        NSString *name = [[NSString alloc] initWithBytes:sequence + 3 length:sizeof(sequence) - 3 encoding:NSUTF8StringEncoding];
        name = [@"\uFEFF" stringByAppendingString:name];
        NSArray<NSString *> *names = @[name, @"", name];
        NSArray<NSString *> *returnedNames = [client texts:names error:&error];
        CHECK([returnedNames isEqualToArray:names] && returnedNames.count == 3 && error == nil);
        CHECK([[returnedNames.firstObject dataUsingEncoding:NSUTF8StringEncoding] isEqualToData:[NSData dataWithBytes:sequence length:sizeof(sequence)]]);
        CHECK([client texts:@[] error:&error].count == 0 && error == nil);
        CHECK([client texts:(NSArray<NSString *> *)(id)@[@42] error:&error] == nil && error.code == PG_INVALID_ARGUMENT);
        NSString *largeText = [@"" stringByPaddingToLength:32 * 1024 * 1024 withString:@"x" startingAtIndex:0];
        CHECK(([client texts:@[largeText, largeText] error:&error] == nil && error.code == PG_RESOURCE_EXHAUSTED));

        NSMutableData *mutableBlob = [original mutableCopy];
        NSMutableArray<NSData *> *inputBlobs = [NSMutableArray arrayWithArray:@[mutableBlob, [NSData data], mutableBlob]];
        NSMutableString *mutableName = [name mutableCopy];
        NSArray<NSString *> *inputNames = @[mutableName, @"", mutableName];
        PGOptionsBatch *batch = [[PGOptionsBatch alloc] initWithNames:inputNames blobs:inputBlobs];
        ((uint8_t *)mutableBlob.mutableBytes)[1] = 7;
        [inputBlobs removeAllObjects];
        [mutableName appendString:@" changed"];
        PGOptionsBatch *out = [client batch:batch error:&error];
        CHECK([out isEqual:batch] && out.hash == batch.hash && [out.names isEqualToArray:names]);
        CHECK(out.blobs.count == 3 && [out.blobs[0] isEqualToData:original] && out.blobs[1].length == 0 && [out.blobs[2] isEqualToData:original]);
        CHECK(![out.blobs[0] isKindOfClass:[NSMutableData class]]);
        CHECK([client batch:[PGOptionsBatch makeWithConfiguration:nil] error:&error].blobs == nil);
        PGOptionsBatch *emptyBlobs = [[PGOptionsBatch alloc] initWithNames:@[] blobs:@[]];
        CHECK([client batch:emptyBlobs error:&error].blobs != nil && [client batch:emptyBlobs error:&error].blobs.count == 0);
        NSString *defaultName = [[NSString alloc] initWithBytes:greeting length:sizeof(greeting) - 1 encoding:NSUTF8StringEncoding];
        CHECK(([[PGOptionsBatch makeWithConfiguration:nil].names isEqualToArray:@[defaultName, @"", defaultName]]));

        NSArray<NSNumber *> *wideBoxes = @[@(UINT64_MAX), @(UINT64_C(9007199254740993)), @(UINT64_MAX)];
        NSArray<NSNumber *> *boxed = [client boxes:wideBoxes error:&error];
        CHECK([boxed isEqualToArray:wideBoxes] && boxed[0].unsignedLongLongValue == UINT64_MAX && boxed[1].unsignedLongLongValue == UINT64_C(9007199254740993));
        CHECK([client boxes:@[] error:&error].count == 0 && error == nil);
        CHECK([client boxes:@[@(-1)] error:&error] == nil && error.code == PG_INVALID_ARGUMENT);
        CHECK([client boxes:@[@YES] error:&error] == nil && error.code == PG_INVALID_ARGUMENT);
        CHECK([client boxes:@[@1.0] error:&error] == nil && error.code == PG_INVALID_ARGUMENT);
        NSArray<NSNumber *> *bools = @[@YES, @NO, @YES];
        CHECK([[client bits:bools error:&error] isEqualToArray:bools] && error == nil);
        CHECK([client bits:@[@1] error:&error] == nil && error.code == PG_INVALID_ARGUMENT);

        NSMutableArray<NSNumber *> *floatList = [NSMutableArray arrayWithArray:@[@(-0.0f), @(INFINITY), @(NAN)]];
        PGOptionsNumericLists *numeric = [PGOptionsNumericLists makeWithConfiguration:^(PGOptionsNumericListsOptions *fields) {
            fields.samples = floatList;
        }];
        [floatList removeAllObjects];
        PGOptionsNumericLists *numericResult = [client numbers:numeric error:&error];
        CHECK([numericResult isEqual:numeric] && numericResult.hash == numeric.hash);
        CHECK(signbit(numericResult.samples[0].floatValue) && isinf(numericResult.samples[1].floatValue) && isnan(numericResult.samples[2].floatValue));
        CHECK(signbit(numericResult.measurements[0].doubleValue) && numericResult.measurements[1].doubleValue == 1.5);
        CHECK(numericResult.int8Values[0].charValue == INT8_MIN && numericResult.int8Values[1].charValue == INT8_MAX && numericResult.uint8Values[1].unsignedCharValue == UINT8_MAX);
        CHECK(numericResult.int16Values[0].shortValue == INT16_MIN && numericResult.int16Values[1].shortValue == INT16_MAX && numericResult.uint16Values[1].unsignedShortValue == UINT16_MAX);
        CHECK(numericResult.int32Values[0].intValue == INT32_MIN && numericResult.int32Values[1].intValue == INT32_MAX && numericResult.uint32Values[1].unsignedIntValue == UINT32_MAX);
        CHECK(numericResult.int64Values[0].longLongValue == INT64_MIN && numericResult.int64Values[1].longLongValue == INT64_MAX && numericResult.uint64Values[0].unsignedLongLongValue == UINT64_MAX);
        PGOptionsNumericLists *positiveZero = [PGOptionsNumericLists makeWithConfiguration:^(PGOptionsNumericListsOptions *fields) {
            fields.samples = @[@(0.0f), @(INFINITY), @(NAN)];
        }];
        CHECK(![numericResult isEqual:positiveZero]);
        CHECK([client numbers:[PGOptionsNumericLists makeWithConfiguration:nil] error:&error].samples == nil);
        PGOptionsNumericLists *emptySamples = [PGOptionsNumericLists makeWithConfiguration:^(PGOptionsNumericListsOptions *fields) {
            fields.samples = @[];
        }];
        CHECK([client numbers:emptySamples error:&error].samples != nil && [client numbers:emptySamples error:&error].samples.count == 0);

        BOOL invalidListDefault = NO;
        @try {
            (void)[PGOptionsNumericLists makeWithConfiguration:^(PGOptionsNumericListsOptions *fields) {
                fields.int8Values = @[@128];
            }];
        } @catch (NSException *exception) {
            invalidListDefault = [exception.name isEqualToString:NSInvalidArgumentException];
        }
        CHECK(invalidListDefault);

        BOOL invalidFloatList = NO;
        @try {
            (void)[PGOptionsNumericLists makeWithConfiguration:^(PGOptionsNumericListsOptions *fields) {
                fields.samples = @[@(DBL_MAX)];
            }];
        } @catch (NSException *exception) {
            invalidFloatList = [exception.name isEqualToString:NSInvalidArgumentException];
        }
        CHECK(invalidFloatList);

        PGObjcProvider *managed = PGOptionsOptionsStoreBind([ObjcOptionsStore new], context, &error);
        CHECK(managed != nil);
        pg_token managedToken = {0};
        CHECK([managed retainNativeOwner:&managedToken error:&error]);
        CHECK(pg_fixture_verify_options(managedToken) == PG_OK);
        CHECK(pg_provider_release(managedToken) == PG_OK);
        CHECK([managed closeWithError:&error]);
        client = nil;
        CHECK([owner closeWithError:&error]);
        CHECK(pg_context_close(context) == PG_OK);
        CHECK(pg_context_release(context) == PG_OK);
    }
}
