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

static void verifyCppProvider(polyglue_token context) {
    polyglue_token token = {0};
    require(bind_cpp_configuration(context, &token) == POLYGLUE_OK);
    NSError *error = nil;
    PolyGlueObjcProvider *owner = [PolyGlueObjcProvider retainingNativeOwner:token error:&error];
    require(owner != nil && polyglue_provider_release(token) == POLYGLUE_OK);
    id<PolyGlueModesConfiguration> api = PolyGlueModesConfigurationConnect(owner, &error);
    require(api != nil && [owner closeWithError:&error]);

    PolyGlueModesAccess mask = PolyGlueModesAccessRead | PolyGlueModesAccessRemote;
    require(mask == UINT32_C(2147483649));
    PolyGlueModesSettings *settings = [[PolyGlueModesSettings alloc] initWithMode:PolyGlueModesModeDefault access:mask];
    PolyGlueModesEnvelope *envelope = [[PolyGlueModesEnvelope alloc] initWithSettings:settings];
    PolyGlueModesEnvelope *response = [api configure:envelope error:&error];
    require([response isEqual:envelope] && response.hash == envelope.hash);

    PolyGlueModesMode mode = PolyGlueModesModeCurrent;
    require([api select:PolyGlueModesModeDefault access:PolyGlueModesAccessAll result:&mode error:&error] && mode == INT32_MIN);
    require(![api select:(PolyGlueModesMode)42 access:PolyGlueModesAccessNone result:&mode error:&error] && error.code == PolyGlueStatusInvalidArgument);
    require(![api invalidResultWithResult:&mode error:&error] && error.code == PolyGlueStatusInvalidDescriptor && mode == INT32_MIN);
}

static void verifyObjcProvider(polyglue_token context) {
    NSError *error = nil;
    PolyGlueObjcProvider *owner = PolyGlueModesConfigurationBind([[ObjcConfiguration alloc] init], context, &error);
    require(owner != nil);
    polyglue_token token = {0};
    require([owner retainNativeOwner:&token error:&error] && verify_foreign_configuration(token) == POLYGLUE_OK);
    require(polyglue_provider_release(token) == POLYGLUE_OK);

    id<PolyGlueModesConfiguration> api = PolyGlueModesConfigurationConnect(owner, &error);
    require(api != nil && [owner closeWithError:&error]);
    PolyGlueModesAccess mask = PolyGlueModesAccessNone;
    require(![api invalidFlagsWithResult:&mask error:&error] && error.code == PolyGlueStatusInvalidDescriptor && mask == PolyGlueModesAccessNone);
}

int main(void) {
    @autoreleasepool {
        polyglue_token context = {0};
        require(polyglue_context_open(&context) == POLYGLUE_OK);
        @autoreleasepool {
            verifyCppProvider(context);
            verifyObjcProvider(context);
        }
        require(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
        puts("Objective-C enum and flags interop passed");
    }
}
