#import "zoo-night-feeder.h"

NS_ASSUME_NONNULL_BEGIN

// An Objective-C night feeder. Passed or stored as a feeder, it still binds as a night feeder, so C++ casts it down.
@interface ObjcNightFeeder : NSObject <ZooNightFeeder>
@end

NS_ASSUME_NONNULL_END
