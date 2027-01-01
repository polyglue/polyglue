#import "MAPMarkerAdapter.h"

#import "geo-marker-handle.h"
#import "MAPMarker.h"
#import "MAPMarkerHandle.h"

@implementation MAPMarkerAdapter

+ (BOOL)validTitle:(NSString *)title error:(NSError *_Nullable *_Nullable)error {
    if (title.length > 0) {
        return YES;
    }

    if (error != NULL) {
        *error = [NSError errorWithDomain:@"MAPMarker" code:1 userInfo:@{NSLocalizedDescriptionKey : @"The marker has no title"}];
    }

    return NO;
}

+ (nullable id<GeoMarkerHandle>)toRepresentation:(MAPMarker *)value error:(NSError *_Nullable *_Nullable)error {
    return [self validTitle:value.title error:error] ? [[MAPMarkerHandle alloc] initWithMarker:value] : nil;
}

+ (nullable MAPMarker *)fromRepresentation:(id<GeoMarkerHandle>)value error:(NSError *_Nullable *_Nullable)error {
    NSString *title = [value titleWithError:error];

    if (title == nil || ![self validTitle:title error:error]) {
        return nil;
    }

    int32_t (^onTap)(void) = ^int32_t {
        int32_t taps = -1;
        return [value tapWithResult:&taps error:nil] ? taps : -1;
    };
    return [[MAPMarker alloc] initWithTitle:title onTap:onTap];
}

@end
