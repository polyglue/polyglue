#pragma once

#import <polyglue/objc-data.h>
#include <polyglue/data.h>

NS_ASSUME_NONNULL_BEGIN

@interface PolyGlueObjcData ()
- (instancetype)initTakingToken:(polyglue_token)token;
- (polyglue_token)token;
@end

namespace polyglue {

// A DataRef crosses as the C token of a data object. A borrowed token is retained, and an owned result is adopted.
class ObjcData {
   public:
    static PolyGlueObjcData *_Nullable retain(polyglue_token token);
    static PolyGlueObjcData *adopt(polyglue_token token);
    static polyglue_status POLYGLUE_CALL read(void *cookie, polyglue_bytes_view view);
    static polyglue_status POLYGLUE_CALL write(void *cookie, polyglue_mutable_bytes_view view);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
