#pragma once

#import <polyglue/objc-provider.h>

NS_ASSUME_NONNULL_BEGIN

@interface PolyGlueObjcProvider ()
- (instancetype)initTakingOwner:(polyglue_token)owner;
- (polyglue_status)readOwner:(polyglue_token *)owner;
@end

NS_ASSUME_NONNULL_END
