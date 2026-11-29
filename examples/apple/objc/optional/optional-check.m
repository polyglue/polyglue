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
        settings = [PGOptionsSettings makeWithAccountId:8 configure:^(PGOptionsSettingsOptions *fields) {
            fields.maximum = 0;
        }];
        CHECK(settings.accountId == 8 && settings.maximum == 0);

        PGOptionsOptions *invalidBoolean = [[PGOptionsOptions alloc] initWithLabel:nil payload:nil enabled:@0 limit:nil ratio:nil mode:nil];
        CHECK(![client select:invalidBoolean result:&selected error:&error] && error.code == PG_INVALID_ARGUMENT);
        PGOptionsOptions *invalidMode = [[PGOptionsOptions alloc] initWithLabel:nil payload:nil enabled:nil limit:nil ratio:nil mode:@0];
        CHECK(![client select:invalidMode result:&selected error:&error] && error.code == PG_INVALID_ARGUMENT);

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
