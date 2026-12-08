#pragma once

#include <polyglue/data.h>
#import <polyglue/objc-data.h>

NS_ASSUME_NONNULL_BEGIN

@interface PolyGlueObjcData ()
- (instancetype)initTakingToken:(polyglue::abi::Token)token;
- (polyglue::abi::Token)token;
@end

namespace polyglue {

// A DataRef crosses as the C token of a data object. A borrowed token is retained, and an owned result is adopted.
class ObjcData {
   public:
    static PolyGlueObjcData *_Nullable retain(abi::Token token);
    static PolyGlueObjcData *adopt(abi::Token token);
    static abi::Status POLYGLUE_CALL read(void *cookie, abi::BytesView view);
    static abi::Status POLYGLUE_CALL write(void *cookie, abi::MutableBytesView view);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
