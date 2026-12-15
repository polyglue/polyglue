#import "objc-timeline-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C retoucher. It reads and brightens the photos C++ lends it, keeps the shared photos it pins, frames or develops and prints new shared photos.
@interface ObjcTimelineRetoucher : NSObject <TimelineRetoucher>
@property(nonatomic, readonly, nullable) PolyGlueObjcData *pinned;
@property(atomic, readonly, nullable) PolyGlueObjcData *developed;
@property(nonatomic, readonly, nullable) PolyGlueObjcData *framed;
@property(nonatomic, readonly) NSArray<PolyGlueObjcData *> *kept;
// The photos the last proofs stream sent, which the checks write once every item was released.
@property(atomic, readonly) NSArray<PolyGlueObjcData *> *streamed;
@end

NS_ASSUME_NONNULL_END
