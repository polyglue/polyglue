#pragma once

#import <polyglue/objc-provider.h>

NS_ASSUME_NONNULL_BEGIN

@interface PolyGlueObjcProvider ()
- (instancetype)initTakingOwner:(polyglue_token)owner;
- (polyglue_status)readOwner:(polyglue_token *)owner;
@end

FOUNDATION_EXPORT BOOL PolyGlueObjcCheck(polyglue_status status, NSError *_Nullable *_Nullable error);
FOUNDATION_EXPORT polyglue_status PolyGlueObjcProviderFailure(NSError *_Nullable error);
FOUNDATION_EXPORT void POLYGLUE_CALL PolyGlueObjcDestroyProvider(void *cookie);

NS_ASSUME_NONNULL_END
