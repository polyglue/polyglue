#pragma once

#include <polyglue/abi.h>
#include <polyglue/objc-interface-private.h>
#import <polyglue/objc-weak-ref.h>

NS_ASSUME_NONNULL_BEGIN

namespace polyglue {

// Opens the owner token of a live implementation as the Objective-C object of its interface.
using ObjcWeakOpen = id _Nullable (^)(abi::Token owner);

}  // namespace polyglue

@interface PolyGlueObjcWeakRef ()
- (instancetype)initTakingWeak:(polyglue::abi::Token)weak open:(polyglue::ObjcWeakOpen)open;
- (polyglue::abi::Token)token;
@end

namespace polyglue {

// A WeakRef crosses as the C token of a weak ticket. A borrowed ticket is retained, and an owned result is adopted.
class ObjcWeak {
   public:
    static PolyGlueObjcWeakRef *_Nullable retain(abi::Token weak, ObjcWeakOpen open);
    static PolyGlueObjcWeakRef *adopt(abi::Token weak, ObjcWeakOpen open);

    // Each generated interface opens a live owner through its own adopt, so a reference received from native code locks to the interface it names.
    template <typename Table>
    static ObjcWeakOpen opener() {
        return ^id _Nullable(abi::Token owner) {
            return ObjcInterface<Table>::adopt(owner);
        };
    }
};

}  // namespace polyglue

NS_ASSUME_NONNULL_END
