#import "objc-slot-partner.h"

#import "objc-clerk.h"

NS_ASSUME_NONNULL_BEGIN

@implementation ObjcSlotPartner

- (BOOL)setClerk:(int32_t)number error:(NSError *_Nullable *_Nullable)error {
    return [PairsClerkService set:[[ObjcClerk alloc] initWithNumber:number] error:error];
}

- (BOOL)clearClerkWithError:(NSError *_Nullable *_Nullable)error {
    return [PairsClerkService clearWithError:error];
}

- (BOOL)notifyClerkWithError:(NSError *_Nullable *_Nullable)error {
    return [PairsClerkService notifyWithError:error];
}

@end

NS_ASSUME_NONNULL_END
