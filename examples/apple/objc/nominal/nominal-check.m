#include <stdio.h>
#include <stdlib.h>

@import Modes;

#include "modes-interop.h"
#import "objc-configuration.h"

static void require(BOOL condition) {
    if (!condition) {
        abort();
    }
}

static void verifyCppProvider(pg_token context) {
    pg_token token = {0};
    require(bind_cpp_configuration(context, &token) == PG_OK);
    NSError *error = nil;
    PGObjcProvider *owner = [PGObjcProvider retainingNativeOwner:token error:&error];
    require(owner != nil && pg_provider_release(token) == PG_OK);
    id<PGModesConfiguration> api = PGModesConfigurationConnect(owner, &error);
    require(api != nil && [owner closeWithError:&error]);

    PGModesAccess mask = PGModesAccessRead | PGModesAccessRemote;
    require(mask == UINT32_C(2147483649));
    PGModesSettings *settings = [[PGModesSettings alloc] initWithMode:PGModesModeDefault access:mask];
    PGModesEnvelope *envelope = [[PGModesEnvelope alloc] initWithSettings:settings];
    PGModesEnvelope *response = [api configure:envelope error:&error];
    require([response isEqual:envelope] && response.hash == envelope.hash);

    PGModesMode mode = PGModesModeCurrent;
    require([api select:PGModesModeDefault access:PGModesAccessAll result:&mode error:&error] && mode == INT32_MIN);
    require(![api select:(PGModesMode)42 access:PGModesAccessNone result:&mode error:&error] && error.code == PG_INVALID_ARGUMENT);
    require(![api invalidResultWithResult:&mode error:&error] && error.code == PG_INVALID_DESCRIPTOR && mode == INT32_MIN);
}

static void verifyObjcProvider(pg_token context) {
    NSError *error = nil;
    PGObjcProvider *owner = PGModesConfigurationBind([[ObjcConfiguration alloc] init], context, &error);
    require(owner != nil);
    pg_token token = {0};
    require([owner retainNativeOwner:&token error:&error] && verify_foreign_configuration(token) == PG_OK);
    require(pg_provider_release(token) == PG_OK);

    id<PGModesConfiguration> api = PGModesConfigurationConnect(owner, &error);
    require(api != nil && [owner closeWithError:&error]);
    PGModesAccess mask = PGModesAccessNone;
    require(![api invalidFlagsWithResult:&mask error:&error] && error.code == PG_INVALID_DESCRIPTOR && mask == PGModesAccessNone);
}

int main(void) {
    @autoreleasepool {
        pg_token context = {0};
        require(pg_context_open(&context) == PG_OK);
        @autoreleasepool {
            verifyCppProvider(context);
            verifyObjcProvider(context);
        }
        require(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
        puts("Objective-C enum and flags interop passed");
    }
}
