#pragma once

#import <polyglue/objc-cancellation.h>
#include <polyglue/async.h>
#include <polyglue/cancellation.h>

NS_ASSUME_NONNULL_BEGIN

@interface PolyGlueObjcCancellationToken ()
- (instancetype)initTakingToken:(polyglue_token)token;
- (polyglue_token)token;
@end

@interface PolyGlueObjcAsyncCall ()
- (instancetype)initWithOperation:(polyglue_token)operation;
@end

namespace polyglue {

// Declared CancellationToken parameters cross as the C token of a token object, and a provider receives its own retained token object.
class ObjcCancellation {
   public:
    static PolyGlueObjcCancellationToken *_Nullable retain(polyglue_token token);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
