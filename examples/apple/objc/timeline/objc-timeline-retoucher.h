#import "objc-timeline-objc.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C retoucher. It reads and brightens the photos C++ lends it, keeps the shared photo it pins and prints new shared photos.
@interface ObjcTimelineRetoucher : NSObject <TimelineRetoucher>
@property(nonatomic, readonly, nullable) PolyGlueObjcData *pinned;
@end

NS_ASSUME_NONNULL_END
