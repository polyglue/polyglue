#import "host-mark-adapter.h"

#import "host-mark.h"
#import "objc-failure.h"
#import "pairs-mark-value.h"

NS_ASSUME_NONNULL_BEGIN

@implementation HostMarkAdapter

+ (nullable PairsMarkValue *)toRepresentation:(HostMark *)value error:(NSError *_Nullable *_Nullable)error {
    return [self accepts:value.weight error:error] ? [[PairsMarkValue alloc] initWithLabel:value.label weight:value.weight] : nil;
}

+ (nullable HostMark *)fromRepresentation:(PairsMarkValue *)value error:(NSError *_Nullable *_Nullable)error {
    return [self accepts:value.weight error:error] ? [[HostMark alloc] initWithLabel:value.label weight:value.weight] : nil;
}

+ (BOOL)accepts:(double)number error:(NSError *_Nullable *_Nullable)error {
    return number >= 0 || [ObjcFailure fail:@"The number is negative" error:error];
}

@end

NS_ASSUME_NONNULL_END
