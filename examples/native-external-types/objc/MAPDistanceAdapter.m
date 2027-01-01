#import "MAPDistanceAdapter.h"

#import "MAPDistance.h"

#include <math.h>

@implementation MAPDistanceAdapter

+ (BOOL)validMeters:(double)meters error:(NSError *_Nullable *_Nullable)error {
    if (isfinite(meters) && meters >= 0.0) {
        return YES;
    }

    if (error != NULL) {
        *error = [NSError errorWithDomain:@"MAPDistance" code:1 userInfo:@{NSLocalizedDescriptionKey : @"The distance is negative"}];
    }

    return NO;
}

+ (nullable NSNumber *)toRepresentation:(MAPDistance *)value error:(NSError *_Nullable *_Nullable)error {
    return [self validMeters:value.meters error:error] ? @(value.meters) : nil;
}

+ (nullable MAPDistance *)fromRepresentation:(NSNumber *)value error:(NSError *_Nullable *_Nullable)error {
    return [self validMeters:value.doubleValue error:error] ? [[MAPDistance alloc] initWithMeters:value.doubleValue] : nil;
}

@end
