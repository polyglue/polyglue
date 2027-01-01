#import <polyglue/objc/data.h>
#import "timeline-retoucher.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C retoucher. It reads and brightens the photos C++ lends it, keeps the shared photos it pins, frames or develops and prints new shared photos.
@interface ObjcTimelineRetoucher : NSObject <TimelineRetoucher>
@property(nonatomic, readonly, nullable) PolyGlueData *pinned;
@property(atomic, readonly, nullable) PolyGlueData *developed;
@property(nonatomic, readonly, nullable) PolyGlueData *framed;
@property(nonatomic, readonly) NSArray<PolyGlueData *> *kept;
// The photos the last proofs stream sent, which the checks write once every item was released.
@property(atomic, readonly) NSArray<PolyGlueData *> *streamed;
@end

NS_ASSUME_NONNULL_END
