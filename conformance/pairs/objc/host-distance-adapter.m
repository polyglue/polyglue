#import "host-distance-adapter.h"

#import "host-distance.h"
#import "objc-failure.h"

NS_ASSUME_NONNULL_BEGIN

@implementation HostDistanceAdapter

+ (nullable NSNumber *)toRepresentation:(HostDistance *)value error:(NSError *_Nullable *_Nullable)error {
    return [self accepts:value.meters error:error] ? @(value.meters) : nil;
}

+ (nullable HostDistance *)fromRepresentation:(NSNumber *)value error:(NSError *_Nullable *_Nullable)error {
    return [self accepts:value.doubleValue error:error] ? [[HostDistance alloc] initWithMeters:value.doubleValue] : nil;
}

+ (BOOL)accepts:(double)number error:(NSError *_Nullable *_Nullable)error {
    return number >= 0 || [ObjcFailure fail:@"The number is negative" error:error];
}

@end

NS_ASSUME_NONNULL_END
