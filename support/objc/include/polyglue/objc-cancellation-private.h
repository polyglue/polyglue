#pragma once

#include <polyglue/async.h>
#include <polyglue/cancellation.h>
#import <polyglue/objc-cancellation.h>

NS_ASSUME_NONNULL_BEGIN

@interface PolyGlueObjcCancellationToken ()
- (instancetype)initTakingToken:(polyglue::abi::Token)token;
- (polyglue::abi::Token)token;
@end

@interface PolyGlueObjcAsyncCall ()
- (instancetype)initWithOperation:(polyglue::abi::Token)operation;
@end

namespace polyglue {

// Declared CancellationToken parameters cross as the C token of a token object, and a provider receives its own retained token object.
class ObjcCancellation {
   public:
    static PolyGlueObjcCancellationToken *_Nullable retain(abi::Token token);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
