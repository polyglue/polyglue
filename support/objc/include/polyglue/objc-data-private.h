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
    // An Objective-C implementation receives the bytes of a view it was lent as its own data, so nothing it keeps can outlive the caller's bytes.
    static NSData *copy(abi::BytesView view);
    static NSMutableData *copy(abi::MutableBytesView view);
    // Copies the data an implementation changed back into the caller's mutable view. A view keeps its size, so a different length fails.
    static void writeBack(NSData *value, abi::MutableBytesView view);
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
