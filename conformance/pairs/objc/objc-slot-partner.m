#import "objc-slot-partner.h"

#import <polyglue/objc/service-registry.h>
#import "pairs-clerk.h"
#import "objc-clerk.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcSlotPartner

- (BOOL)setClerk:(int32_t)number error:(NSError *_Nullable *_Nullable)error {
    return [PolyGlueServiceRegistry set:@protocol(PairsClerk) object:[[ObjcClerk alloc] initWithNumber:number] error:error];
}

- (BOOL)clearClerkWithError:(NSError *_Nullable *_Nullable)error {
    return [PolyGlueServiceRegistry clear:@protocol(PairsClerk) error:error];
}

@end

NS_ASSUME_NONNULL_END
