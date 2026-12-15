@import Kitchen;

NS_ASSUME_NONNULL_BEGIN

// An Objective-C tare scale of the kitchen module. It inherits the pantry scale, so it keeps its tare when it crosses as a scale.
@interface ObjcTareScale : NSObject <KitchenTareScale>
@end

NS_ASSUME_NONNULL_END
