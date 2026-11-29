#pragma once

#import <polyglue/objc-provider.h>

NS_ASSUME_NONNULL_BEGIN

@interface PGObjcProvider ()
- (instancetype)initTakingOwner:(pg_token)owner;
- (pg_status)readOwner:(pg_token *)owner;
@end

FOUNDATION_EXPORT BOOL PGObjcCheck(pg_status status, NSError *_Nullable *_Nullable error);
FOUNDATION_EXPORT pg_status PGObjcProviderFailure(NSError *_Nullable error);
FOUNDATION_EXPORT void PG_CALL PGObjcDestroyProvider(void *cookie);

NS_ASSUME_NONNULL_END
